// Prompt chaining: a fixed sequence of model calls, each working on the output of the one before, with a
// check written in ordinary code (a gate) after every step. A failed gate stops the chain, so the later
// steps are never paid for. The model calls here are stand-ins: simple rules on the words of the text.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class PromptChaining
{
    private const int In = 0, Out = 1, Gate = 2; // the columns of the calls table

    /// <summary>One step of the chain. Op is what the stand-in call does ("first", "upper", "append", "drop"
    /// or "swap"), and Gate the check after it ("max", "min", "has", "lacks" or "none").</summary>
    public sealed record Step(string Op, int N, string Text, string To, string Gate, int GateN, string GateWord);

    private static string[] Split(string text) => text.Split(' ', StringSplitOptions.RemoveEmptyEntries);

    /// <summary>The stand-in for one model call: apply the step's rule to the words of the text.</summary>
    public static string ScriptedStep(Step step, string text)
    {
        IEnumerable<string> words = Split(text);
        words = step.Op switch
        {
            "first" => words.Take(step.N), // keep the first n words, as a crude summary
            "upper" => words.Select(word => word.ToUpperInvariant()), // capitals, as a headline
            "append" => words.Concat(Split(step.Text)), // add fixed words at the end
            "drop" => words.Where(word => word != step.Text), // remove every copy of a word
            "swap" => words.Select(word => word == step.Text ? step.To : word), // replace a word by another
            _ => words,
        };
        return string.Join(" ", words);
    }

    /// <summary>The check after a step: plain code, not a model.</summary>
    public static bool GatePasses(Step step, string text)
    {
        string[] words = Split(text);
        return step.Gate switch
        {
            "max" => words.Length <= step.GateN,
            "min" => words.Length >= step.GateN,
            "has" => words.Contains(step.GateWord),
            "lacks" => !words.Contains(step.GateWord),
            _ => true, // "none": no check
        };
    }

    /// <summary>A gate as a few words, to label the edge it guards.</summary>
    private static string GateText(Step step) => step.Gate switch
    {
        "max" => $"at most {step.GateN} words",
        "min" => $"at least {step.GateN} words",
        "has" => $"has {step.GateWord}",
        "lacks" => $"no {step.GateWord}",
        _ => "no check",
    };

    /// <summary>Run the chain on the text in data. Node 0 of the graph is the input, node k the k-th step and
    /// the last node the output. Return the number of the step whose gate failed (0 if none did), the text
    /// at the end, and the tokens used (words read plus words written, over the calls made).</summary>
    public static (int Stopped, string Output, int Tokens) Chain(TracedGraph g, TracedText data, TracedGrid calls, Tracer t,
        IReadOnlyList<Step> steps)
    {
        int n = steps.Count;
        for (int k = 0; k < n; k++)
        {
            g.LabelEdge(k + 1, k + 2, GateText(steps[k]));
        }
        g.MarkNode(0, "done");
        int tokens = 0;
        for (int k = 0; k < n; k++)
        {
            int node = k + 1;
            g.MarkEdge(node - 1, node, "path");
            g.MarkNode(node, "active");
            string before = data.ToString();
            string after = ScriptedStep(steps[k], before);
            data.Splice(0, before.Length, after);
            int row = calls.AddRow(g.Label(node));
            int read = Split(before).Length;
            int written = Split(after).Length;
            calls.Set(row, In, read);
            calls.Set(row, Out, written);
            tokens += read + written;
            t.Set("tokens used", tokens);
            if (!GatePasses(steps[k], after))
            {
                calls.SetText(row, Gate, "fail");
                calls.Mark(row, Gate, "rejected");
                g.MarkNode(node, "rejected");
                g.MarkEdge(node, node + 1, "rejected");
                int skipped = n - node;
                if (skipped == 0)
                {
                    t.Note($"The gate after {g.Label(node)} fails ({GateText(steps[k])}): nothing is delivered");
                }
                else
                {
                    t.Note($"The gate after {g.Label(node)} fails ({GateText(steps[k])}): the chain stops, and the {skipped} later {(skipped == 1 ? "step is" : "steps are")} never called");
                }
                return (node, after, tokens);
            }
            calls.SetText(row, Gate, "ok");
            calls.Mark(row, Gate, "done");
            g.MarkNode(node, "done");
        }
        g.MarkEdge(n, n + 1, "path");
        g.MarkNode(n + 1, "done");
        return (0, data.ToString(), tokens);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Running");
        t.Legend("done", "Passed");
        t.Legend("rejected", "Stopped at the gate");
        t.Legend("path", "Handed on");
        TracedGraph g = t.Graph("chain", input.GetProperty("graph"));
        TracedText data = t.Text("data", input.GetProperty("text").GetString()!);
        TracedGrid calls = t.Table("calls", [], ["in", "out", "gate"]);
        var steps = input.GetProperty("steps").EnumerateArray().Select(step => new Step(
            step.GetProperty("op").GetString()!, step.GetProperty("n").GetInt32(), step.GetProperty("text").GetString()!,
            step.GetProperty("to").GetString()!, step.GetProperty("gate").GetString()!,
            step.GetProperty("gate_n").GetInt32(), step.GetProperty("gate_word").GetString()!)).ToList();
        Chain(g, data, calls, t, steps);
    }
}
