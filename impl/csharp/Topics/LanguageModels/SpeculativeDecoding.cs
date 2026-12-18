// Speculative decoding: a small draft model guesses the next k tokens, the large target model checks
// all of them in one pass and keeps the longest run it agrees with, then adds one token of its own.
// The text is exactly what the target would have written alone, in fewer target passes when the
// draft guesses well.
//
// Both models are scripted stand-ins: each is a table from the last few tokens to the next one.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class SpeculativeDecoding
{
    public const string End = "<end>";
    public const int TargetOrder = 4; // the target looks at up to this many tokens back
    public const int DraftOrder = 1; // the draft only at the last one

    /// <summary>The next token after the context: the entry for its longest listed ending, at most order tokens long.</summary>
    public static string ScriptedModel(Dictionary<string, string> table, int order, List<string> context)
    {
        for (int length = Math.Min(order, context.Count); length > 0; length--)
        {
            string key = string.Join(" ", context.Skip(context.Count - length));
            if (table.TryGetValue(key, out string? next))
            {
                return next;
            }
        }
        return End;
    }

    /// <summary>What the target writes by itself: one pass per token.</summary>
    public static List<string> PlainDecoding(Dictionary<string, string> target, List<string> prompt, int limit)
    {
        var text = new List<string>(prompt);
        while (text.Count - prompt.Count < limit)
        {
            string token = ScriptedModel(target, TargetOrder, text);
            if (token == End)
            {
                break;
            }
            text.Add(token);
        }
        return text.Skip(prompt.Count).ToList();
    }

    /// <summary>Write up to limit tokens after the prompt. Returns the tokens, the target passes and the draft passes.</summary>
    public static (List<string> Text, int TargetPasses, int DraftPasses) Decode(
        Dictionary<string, string> target, Dictionary<string, string> draft, List<string> prompt, int k, int limit,
        int targetCost, int draftCost, TracedGrid rounds, TracedGrid output, TracedPlot chart, Tracer t)
    {
        var text = new List<string>(prompt);
        int written = 0;
        int targetPasses = 0;
        int draftPasses = 0;
        int wasted = 0;
        bool finished = false;
        while (written < limit && !finished)
        {
            // The draft model writes k tokens, one cheap pass each.
            var guesses = new List<string>();
            int row = rounds.AddRow($"draft {targetPasses + 1}");
            while (guesses.Count < k)
            {
                string guess = ScriptedModel(draft, DraftOrder, text.Concat(guesses).ToList());
                draftPasses++;
                if (guess == End)
                {
                    break; // the draft has nothing to propose; whether the text ends here is for the target to say
                }
                guesses.Add(guess);
                rounds.SetText(row, guesses.Count - 1, guess);
            }
            t.Set("draft passes", draftPasses);

            // One target pass gives the target's own choice after the text and after each guess.
            var choices = new List<string>();
            for (int i = 0; i <= guesses.Count; i++)
            {
                choices.Add(ScriptedModel(target, TargetOrder, text.Concat(guesses.Take(i)).ToList()));
            }
            targetPasses++;
            t.Set("target passes", targetPasses);
            int check = rounds.AddRow($"target {targetPasses}");
            int accepted = 0;
            while (accepted < guesses.Count && guesses[accepted] == choices[accepted])
            {
                rounds.SetText(check, accepted, choices[accepted]);
                rounds.Mark(row, accepted, "done");
                accepted++;
            }
            for (int i = accepted; i < guesses.Count; i++)
            {
                rounds.Mark(row, i, "rejected");
            }
            wasted += guesses.Count - accepted;
            rounds.SetText(check, accepted, choices[accepted]);
            rounds.Mark(check, accepted, "target");

            // Keep the agreed guesses, then the target's own token: a correction, or one more token for free.
            for (int i = 0; i <= accepted; i++)
            {
                string token = i < accepted ? guesses[i] : choices[accepted];
                if (token == End || written == limit)
                {
                    finished = true;
                    break;
                }
                text.Add(token);
                output.SetText(0, written, token);
                output.Mark(0, written, i < accepted ? "done" : "target");
                written++;
            }
            t.Set("tokens written", written);
            t.Set("guesses thrown away", wasted);
            chart.Add("plain decoding", written, written);
            chart.Add("speculative", written, targetPasses);
        }
        t.Set("cost", targetPasses * targetCost + draftPasses * draftCost);
        return (text.Skip(prompt.Count).ToList(), targetPasses, draftPasses);
    }

    private static Dictionary<string, string> TableOf(JsonElement spec) =>
        spec.EnumerateObject().ToDictionary(entry => entry.Name, entry => entry.Value.GetString()!);

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Guess the target agrees with");
        t.Legend("rejected", "Guess thrown away");
        t.Legend("target", "The target's own token");
        List<string> prompt = input.GetProperty("prompt").GetString()!.Split(' ', StringSplitOptions.RemoveEmptyEntries).ToList();
        int k = input.GetProperty("k").GetInt32();
        int limit = input.GetProperty("max_tokens").GetInt32();
        int targetCost = input.GetProperty("costs").GetProperty("target").GetInt32();
        int draftCost = input.GetProperty("costs").GetProperty("draft").GetInt32();
        Dictionary<string, string> target = TableOf(input.GetProperty("target"));
        Dictionary<string, string> draft = TableOf(input.GetProperty("draft"));
        TracedGrid rounds = t.Table("rounds", new List<string>(), Enumerable.Range(1, k + 1).Select(i => i.ToString()).ToList());
        TracedGrid output = t.Table("output", ["token"], Enumerable.Range(1, limit).Select(i => i.ToString()).ToList());
        TracedPlot chart = t.Plot("target passes", ["plain decoding", "speculative"], "tokens written", "target passes");
        t.Set("k", k);
        var (text, targetPasses, draftPasses) =
            Decode(target, draft, prompt, k, limit, targetCost, draftCost, rounds, output, chart, t);
        List<string> plain = PlainDecoding(target, prompt, limit);
        // Plain decoding also needs the pass that says "stop here" when the text ends before the limit.
        int plainPasses = plain.Count + (plain.Count < limit ? 1 : 0);
        t.Set("cost of plain decoding", plainPasses * targetCost);
        string same = text.SequenceEqual(plain) ? "The same text as" : "A different text from";
        t.Note($"{same} plain decoding. Target passes: {targetPasses} instead of {plainPasses}. Draft passes: {draftPasses}");
    }
}
