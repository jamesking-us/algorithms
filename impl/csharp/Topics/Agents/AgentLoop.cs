// The agent loop: call the model, run the tools it asks for, append the results to the transcript, and
// repeat until the model answers without a tool call or the harness stops the loop (a turn limit, or the
// same call returning the same result several times in a row). The model here is a stand-in: a short
// table of rules that looks only at the results of the last turn. A token is a word.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class AgentLoop
{
    private const int Role = 0, Tokens = 1, Context = 2; // the columns of the transcript
    private const int Hits = 0, Reads = 1; // the columns of the files table
    private const int Fired = 0; // the column of the rules table

    /// <summary>One line of the stand-in model. After is "user" or the tool whose result came last; Has is a
    /// word the last results must hold, or "" for any; no Calls means: answer.</summary>
    public sealed record Rule(string After, string Has, List<List<string>> Calls, string Answer);

    /// <summary>Why the loop stopped ("answered", "max turns" or "doom loop"), the answer ("" if there is
    /// none), the number of turns, and the transcript as (role, content) pairs.</summary>
    public sealed record Outcome(string Reason, string Answer, int Turns, List<(string Role, string Content)> Messages);

    private static string[] Split(string text) => text.Split(' ', StringSplitOptions.RemoveEmptyEntries);

    /// <summary>The calls of one turn as text: "read a.txt; read b.txt".</summary>
    private static string Show(List<List<string>> calls) => string.Join("; ", calls.Select(call => string.Join(" ", call)));

    /// <summary>The value of a word of one to six digits, or -1 if it is anything else.</summary>
    private static int Number(string word)
    {
        if (word.Length < 1 || word.Length > 6)
        {
            return -1;
        }
        int value = 0;
        foreach (char ch in word)
        {
            if (ch < '0' || ch > '9')
            {
                return -1;
            }
            value = value * 10 + (ch - '0');
        }
        return value;
    }

    /// <summary>Replace a placeholder: "$2" stands for the second word of the last results, "?" if there is none.</summary>
    private static string Fill(string word, string[] seen)
    {
        if (word.Length == 2 && word[0] == '$' && word[1] >= '1' && word[1] <= '9')
        {
            int k = word[1] - '1';
            return k < seen.Length ? seen[k] : "?";
        }
        return word;
    }

    /// <summary>A rule as one line of text, for the rules table.</summary>
    private static string Describe(Rule rule)
    {
        string when = "after " + rule.After;
        if (rule.Has != "")
        {
            when += " with " + rule.Has;
        }
        return rule.Calls.Count == 0 ? $"{when}: answer {rule.Answer}" : $"{when}: {Show(rule.Calls)}";
    }

    /// <summary>The stand-in for a language model: the number of the first rule that fits what came last, or
    /// -1. after is "user" or the tool whose result came last, and seen the words of the last results.</summary>
    public static int ScriptedModel(IReadOnlyList<Rule> rules, string after, string[] seen)
    {
        for (int k = 0; k < rules.Count; k++)
        {
            if (rules[k].After == after && (rules[k].Has == "" || seen.Contains(rules[k].Has)))
            {
                return k;
            }
        }
        return -1;
    }

    /// <summary>A few named files, and the tools that work on them.</summary>
    private sealed class Environment(Tracer t, IReadOnlyList<string> names, IReadOnlyList<string> contents)
    {
        private readonly TracedGrid _table =
            t.Table("files", names.Select((name, f) => $"{name}: {contents[f]}").ToList(), ["hits", "reads"]);

        /// <summary>Execute one tool call and return its result as text.</summary>
        public string RunTool(List<string> call)
        {
            string tool = call[0];
            if (tool == "search" && call.Count == 2) // the names of the files that hold the word
            {
                var found = new List<string>();
                for (int f = 0; f < names.Count; f++)
                {
                    if (Split(contents[f]).Contains(call[1]))
                    {
                        _table.Set(f, Hits, _table.Value(f, Hits) + 1);
                        found.Add(names[f]);
                    }
                }
                return found.Count == 0 ? "no match" : string.Join(" ", found);
            }
            if (tool == "read" && call.Count == 2) // the whole of one file
            {
                for (int f = 0; f < names.Count; f++)
                {
                    if (names[f] == call[1])
                    {
                        _table.Set(f, Reads, _table.Value(f, Reads) + 1);
                        return contents[f];
                    }
                }
                return "no such file";
            }
            if (tool == "add" && call.Count == 3) // the sum of two numbers
            {
                int a = Number(call[1]);
                int b = Number(call[2]);
                return a >= 0 && b >= 0 ? (a + b).ToString() : "not a number";
            }
            return "no such tool";
        }
    }

    /// <summary>Every message so far, in order. The whole of it is the context of the next model call.</summary>
    private sealed class Transcript(Tracer t)
    {
        public TracedGrid Table { get; } = t.Table("transcript", [], ["role", "tokens", "context"]);

        public List<(string Role, string Content)> Messages { get; } = [];

        public int Context { get; private set; } // tokens in the transcript

        /// <summary>Append a message and return its row.</summary>
        public int Add(string role, string content)
        {
            Messages.Add((role, content));
            int row = Table.AddRow($"{Messages.Count}: {content}");
            Table.SetText(row, Role, role);
            Table.Mark(row, Role, role == "user" ? "target" : role == "model" ? "active" : "visited");
            int tokens = Split(content).Length;
            Table.Set(row, Tokens, tokens);
            Context += tokens;
            Table.Set(row, AgentLoop.Context, Context);
            t.Set("context tokens", Context);
            return row;
        }
    }

    /// <summary>Run the loop on one task.</summary>
    public static Outcome Loop(Tracer t, string task, IReadOnlyList<string> names, IReadOnlyList<string> contents,
        IReadOnlyList<Rule> rules, int maxTurns, int repeatLimit)
    {
        var env = new Environment(t, names, contents);
        TracedGrid ruleTable = t.Table("rules", rules.Select(Describe).ToList(), ["fired"]);
        var transcript = new Transcript(t);
        transcript.Add("user", task);
        string after = "user"; // what the model is answering: the user, or the tool whose result came last
        string[] seen = Split(task); // the words of the last results
        int turns = 0;
        int read = 0; // tokens the model has read over all its calls
        string previous = ""; // the calls and results of the turn before
        int repeats = 0;
        while (true)
        {
            if (turns == maxTurns)
            {
                t.Note($"The turn limit of {maxTurns} is reached: the harness stops the loop without an answer");
                return new Outcome("max turns", "", turns, transcript.Messages);
            }
            turns++;
            t.Set("turn", turns);
            read += transcript.Context; // every call reads the whole transcript again
            t.Set("tokens read", read);
            int k = ScriptedModel(rules, after, seen);
            if (k >= 0)
            {
                ruleTable.Set(k, Fired, ruleTable.Value(k, Fired) + 1);
            }
            if (k < 0 || rules[k].Calls.Count == 0) // no tool call: this is the answer, and the loop ends
            {
                string answer = k < 0 ? "I do not know" : string.Join(" ", Split(rules[k].Answer).Select(word => Fill(word, seen)));
                int last = transcript.Add("model", answer);
                transcript.Table.Mark(last, Role, "done");
                return new Outcome("answered", answer, turns, transcript.Messages);
            }
            var calls = rules[k].Calls.Select(call => call.Select(word => Fill(word, seen)).ToList()).ToList();
            transcript.Add("model", Show(calls));
            if (calls.Count > 1)
            {
                t.Note($"One turn asks for {calls.Count} tool calls that do not depend on each other: the harness may run them at the same time");
            }
            var results = new List<string>();
            int row = 0;
            foreach (List<string> call in calls)
            {
                string result = env.RunTool(call);
                row = transcript.Add("tool", result);
                results.Add(result);
            }
            string outcome = Show(calls) + " => " + string.Join("; ", results);
            repeats = outcome == previous ? repeats + 1 : 1;
            previous = outcome;
            if (repeats == repeatLimit)
            {
                transcript.Table.Mark(row, Role, "rejected");
                t.Note($"The same call has returned the same result {repeats} times in a row: the repeat detector stops the loop");
                return new Outcome("doom loop", "", turns, transcript.Messages);
            }
            after = calls[^1][0];
            seen = Split(string.Join(" ", results));
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "User");
        t.Legend("active", "Model");
        t.Legend("visited", "Tool result");
        t.Legend("done", "Final answer");
        t.Legend("rejected", "Loop stopped");
        var names = input.GetProperty("files").EnumerateArray().Select(file => file[0].GetString()!).ToList();
        var contents = input.GetProperty("files").EnumerateArray().Select(file => file[1].GetString()!).ToList();
        var rules = input.GetProperty("rules").EnumerateArray().Select(rule => new Rule(
            rule.GetProperty("after").GetString()!,
            rule.GetProperty("has").GetString()!,
            rule.GetProperty("calls").EnumerateArray()
                .Select(call => call.EnumerateArray().Select(word => word.GetString()!).ToList()).ToList(),
            rule.GetProperty("answer").GetString()!)).ToList();
        Loop(t, input.GetProperty("task").GetString()!, names, contents, rules,
            input.GetProperty("max_turns").GetInt32(), input.GetProperty("repeat_limit").GetInt32());
    }
}
