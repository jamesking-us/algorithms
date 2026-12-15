// Lethal trifecta check: a monitor watches the tool calls of a session and keeps three flags for every
// context (an agent's working memory): it holds private data, it holds untrusted content, it has sent data
// out. Taint flows with the data: a tool's result taints the context it lands in, and a reply carries the
// sender's taint to the receiver. A call that would give one context all three flags is blocked.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class LethalTrifecta
{
    public const int Private = 1, Untrusted = 2, External = 4; // the three flags, as bits
    public const int All = Private | Untrusted | External;
    private static readonly string[] TaintState = ["visited", "target", "frontier", "pivot"]; // taint 0, private, untrusted, both
    private static readonly string[] FlagState = ["target", "frontier", "tree"]; // how to mark each column of the table

    public sealed record Context(string Name, List<string> Tools);

    /// <summary>One step of the session. Gives is the flag the tool's label stands for: 0 for a reply or
    /// a tool with no label.</summary>
    public sealed record Step(int By, int To, string Tool, bool Reply, int Gives);

    private static int Bit(string label) => label switch
    {
        "private" => Private,
        "untrusted" => Untrusted,
        "external" => External,
        _ => 0,
    };

    /// <summary>The data-flow picture: one node per context along the bottom, one per step along the top.
    /// A send draws data out of its caller's context, a read delivers its result into a context, a reply
    /// does both.</summary>
    public static JsonElement SessionGraph(IReadOnlyList<Context> contexts, IReadOnlyList<Step> steps)
    {
        var nodes = new List<object>();
        var edges = new List<int[]>();
        for (int j = 0; j < contexts.Count; j++)
        {
            nodes.Add(new { label = contexts[j].Name, x = (double)(j + 1) / (contexts.Count + 1), y = 0.8 });
        }
        for (int i = 0; i < steps.Count; i++)
        {
            Step step = steps[i];
            int node = contexts.Count + i;
            nodes.Add(new { label = $"{i + 1} {step.Tool}", x = (double)(i + 1) / (steps.Count + 1), y = 0.2 });
            if (step.Reply || step.Gives == External)
            {
                edges.Add([step.By, node]);
            }
            if (step.Reply || step.Gives != External)
            {
                edges.Add([node, step.To]);
            }
        }
        return JsonSerializer.SerializeToElement(new { directed = true, nodes, edges });
    }

    /// <summary>The flags in words, for a note.</summary>
    private static string Describe(int flags)
    {
        var words = new List<string>();
        if ((flags & Private) != 0)
        {
            words.Add("private data");
        }
        if ((flags & Untrusted) != 0)
        {
            words.Add("untrusted content");
        }
        if ((flags & External) != 0)
        {
            words.Add("a way out");
        }
        return words.Count > 0 ? string.Join(" and ", words) : "nothing";
    }

    /// <summary>Check every step in turn. Return the verdict on each ("allowed", "blocked" or "refused")
    /// and the flags each context ends with.</summary>
    public static (List<string> Verdicts, int[] Flags) Monitor(IReadOnlyList<Context> contexts,
        IReadOnlyList<Step> steps, TracedGraph graph, TracedGrid table, Tracer t)
    {
        var flags = new int[contexts.Count];
        var verdicts = new List<string>();
        bool warned = false; // the first untrusted content to arrive gets a note
        for (int i = 0; i < steps.Count; i++)
        {
            Step step = steps[i];
            int by = step.By;
            int to = step.To;
            Context caller = contexts[by];
            int node = contexts.Count + i;
            if (step.Reply)
            {
                t.Set("step", $"{i + 1}: {caller.Name} replies to {contexts[to].Name}");
            }
            else if (to != by)
            {
                t.Set("step", $"{i + 1}: {caller.Name} calls {step.Tool}, result to {contexts[to].Name}");
            }
            else
            {
                t.Set("step", $"{i + 1}: {caller.Name} calls {step.Tool}");
            }
            graph.MarkNode(node, "active");
            if (!step.Reply && !caller.Tools.Contains(step.Tool))
            {
                graph.MarkNode(node, "rejected");
                t.Note($"Step {i + 1}: {caller.Name} has no tool named {step.Tool}, so the call is refused");
                verdicts.Add("refused");
                continue;
            }
            // What the step would add: to the caller's flags, and to the flags of the context it delivers to.
            bool sends = !step.Reply && step.Gives == External;
            int toCaller = sends ? External : 0;
            int delivered;
            if (step.Reply)
            {
                delivered = flags[by] & (Private | Untrusted); // a reply can carry anything its sender holds
            }
            else
            {
                delivered = sends ? 0 : step.Gives;
            }
            if (sends || step.Reply)
            {
                graph.Inspect(by, node);
            }
            if (!sends)
            {
                graph.Inspect(node, to);
            }
            int afterBy = flags[by] | toCaller | (to == by ? delivered : 0);
            int afterTo = flags[to] | delivered | (to == by ? toCaller : 0);
            if (afterBy == All || afterTo == All)
            {
                int victim = afterBy == All ? by : to;
                graph.MarkNode(node, "rejected");
                t.Note($"Step {i + 1} is blocked: {contexts[victim].Name} already holds {Describe(flags[victim])}, "
                    + $"and this would add {Describe(All & ~flags[victim])}: all three");
                verdicts.Add("blocked");
                continue;
            }
            if (sends || step.Reply)
            {
                graph.MarkEdge(by, node, TaintState[flags[by] & (Private | Untrusted)]);
            }
            if (!sends)
            {
                graph.MarkEdge(node, to, TaintState[delivered]);
            }
            foreach (var (context, after) in new[] { (by, afterBy), (to, afterTo) })
            {
                int gained = after & ~flags[context];
                for (int column = 0; column < 3; column++)
                {
                    if ((gained & (1 << column)) != 0)
                    {
                        table.SetText(context, column, "yes");
                        table.Mark(context, column, FlagState[column]);
                    }
                }
                if ((gained & (Private | Untrusted)) != 0)
                {
                    graph.MarkNode(context, TaintState[after & (Private | Untrusted)]);
                }
                if ((gained & Untrusted) != 0 && !warned)
                {
                    warned = true;
                    t.Note($"{contexts[context].Name} now holds untrusted content: whatever it does next may be steered "
                        + "by instructions hidden in that content");
                }
                flags[context] = after;
            }
            graph.MarkNode(node, "done");
            verdicts.Add("allowed");
        }
        return (verdicts, flags);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Allowed");
        t.Legend("rejected", "Blocked");
        t.Legend("target", "Private data");
        t.Legend("frontier", "Untrusted content");
        t.Legend("pivot", "Private and untrusted");
        t.Legend("tree", "Sends out");
        t.Legend("visited", "No taint");
        var contexts = input.GetProperty("contexts").EnumerateArray()
            .Select(c => new Context(c.GetProperty("name").GetString()!,
                c.GetProperty("tools").EnumerateArray().Select(tool => tool.GetString()!).ToList()))
            .ToList();
        var names = contexts.Select(c => c.Name).ToList();
        var steps = new List<Step>();
        foreach (JsonElement step in input.GetProperty("steps").EnumerateArray())
        {
            string tool = step.GetProperty("tool").GetString()!;
            int gives = 0;
            foreach (JsonElement known in input.GetProperty("tools").EnumerateArray())
            {
                if (known.GetProperty("name").GetString() == tool)
                {
                    gives = Bit(known.GetProperty("gives").GetString()!);
                }
            }
            steps.Add(new Step(names.IndexOf(step.GetProperty("by").GetString()!),
                names.IndexOf(step.GetProperty("to").GetString()!), tool, tool == "reply", gives));
        }
        TracedGraph graph = t.Graph("data flow", SessionGraph(contexts, steps));
        TracedGrid table = t.Table("flags", names, ["private data", "untrusted content", "sends out"]);
        var (verdicts, _) = Monitor(contexts, steps, graph, table, t);
        int stopped = verdicts.Count(v => v != "allowed");
        if (stopped == 0)
        {
            t.Note("Every step was allowed: no context ever held all three");
        }
        else
        {
            t.Note($"Steps stopped: {stopped} of {verdicts.Count}. No context ever held all three");
        }
    }
}
