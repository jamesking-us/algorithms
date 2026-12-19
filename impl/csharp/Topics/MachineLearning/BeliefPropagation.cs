// Belief propagation (sum-product): find the marginal probability of every variable of a graphical model
// by passing messages along its edges. A message from i to j says, for each value of j, how well that value
// fits everything on i's side of the edge. On a tree two sweeps give the exact marginals; on a graph with a
// loop the same updates are simply repeated, and the answer is an approximation.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

/// <summary>
/// Binary variables, each with its own evidence (a weight for 0 and for 1), and a table on every
/// edge giving a weight to each pair of values of its two ends. The probability of a full assignment
/// is proportional to the product of all those weights.
/// </summary>
public sealed class BeliefPropagation
{
    private readonly (int U, int V)[] _ends;
    private readonly double[][][] _table; // _table[e][value of first end][value of second end]
    private readonly List<int>[] _incoming; // the messages that arrive at each variable

    public TracedGraph Graph { get; }
    public double[][] Evidence { get; }
    public int Count { get; }
    public int[] Source { get; }
    public int[] Target { get; }
    public double[][] Message { get; set; }

    public BeliefPropagation(JsonElement evidence, JsonElement edges, TracedGraph graph)
    {
        Graph = graph;
        Evidence = [.. evidence.EnumerateArray().Select(Reals)];
        Count = Evidence.Length;
        _ends = [.. edges.EnumerateArray().Select(edge => (edge[0].GetInt32(), edge[1].GetInt32()))];
        _table = [.. edges.EnumerateArray().Select(edge => edge[2].EnumerateArray().Select(Reals).ToArray())];
        // Each edge carries two messages. Message 2e goes from its first end to its second, 2e + 1 back.
        Source = new int[2 * _ends.Length];
        Target = new int[2 * _ends.Length];
        for (int e = 0; e < _ends.Length; e++)
        {
            Source[2 * e] = _ends[e].U;
            Target[2 * e] = _ends[e].V;
            Source[2 * e + 1] = _ends[e].V;
            Target[2 * e + 1] = _ends[e].U;
        }
        Message = [.. Source.Select(_ => new[] { 0.5, 0.5 })];
        _incoming = [.. Enumerable.Range(0, Count).Select(_ => new List<int>())];
        for (int m = 0; m < Source.Length; m++)
        {
            _incoming[Target[m]].Add(m);
        }
    }

    private static double[] Reals(JsonElement list) => [.. list.EnumerateArray().Select(value => value.GetDouble())];

    public static double[] Normalised(double[] weights)
    {
        double total = weights[0] + weights[1];
        return [weights[0] / total, weights[1] / total];
    }

    /// <summary>A probability as text with two decimals, the same in every language.</summary>
    public static string TwoPlaces(double p)
    {
        int hundredths = (int)(p * 100.0 + 0.5);
        return $"{hundredths / 100}.{hundredths / 10 % 10}{hundredths % 10}";
    }

    /// <summary>A probability rounded to three decimals, for showing.</summary>
    public static double ThreePlaces(double p) => (int)(p * 1000.0 + 0.5) / 1000.0;

    /// <summary>A probability as text with three decimals and no leading zero, short enough for a table cell.</summary>
    public static string CellText(double p)
    {
        int thousandths = (int)(p * 1000.0 + 0.5);
        if (thousandths >= 1000)
        {
            return "1";
        }
        return $".{thousandths / 100}{thousandths / 10 % 10}{thousandths % 10}";
    }

    /// <summary>The edge's weight for the sender of message m having one value and the receiver another.</summary>
    private double Compatibility(int m, int fromValue, int toValue)
    {
        double[][] table = _table[m / 2];
        return m % 2 == 0 ? table[fromValue][toValue] : table[toValue][fromValue];
    }

    /// <summary>
    /// Message m worked out from the messages given. For each value of the receiver: sum, over
    /// the sender's values, of the sender's evidence, times the edge's weight, times every message
    /// the sender has received except the one from the receiver.
    /// </summary>
    public double[] Computed(int m, double[][] messages)
    {
        int i = Source[m];
        double[] result = [0.0, 0.0];
        for (int toValue = 0; toValue < 2; toValue++)
        {
            for (int fromValue = 0; fromValue < 2; fromValue++)
            {
                double product = Evidence[i][fromValue] * Compatibility(m, fromValue, toValue);
                foreach (int other in _incoming[i])
                {
                    if (other != (m ^ 1)) // m ^ 1 is the message coming back along the same edge
                    {
                        product *= messages[other][fromValue];
                    }
                }
                result[toValue] += product;
            }
        }
        return Normalised(result);
    }

    /// <summary>A variable's marginal as the messages have it: its evidence times every incoming message.</summary>
    public double[] Belief(int i)
    {
        double[] weights = [Evidence[i][0], Evidence[i][1]];
        foreach (int m in _incoming[i])
        {
            weights[0] *= Message[m][0];
            weights[1] *= Message[m][1];
        }
        return Normalised(weights);
    }

    /// <summary>Compute one message from the current ones and show it on its edge.</summary>
    private void Send(int m)
    {
        Message[m] = Computed(m, Message);
        Graph.LabelEdge(Source[m], Target[m], TwoPlaces(Message[m][1]));
    }

    public void ShowBeliefs()
    {
        for (int i = 0; i < Count; i++)
        {
            Graph.SetValue(i, ThreePlaces(Belief(i)[1]));
        }
    }

    /// <summary>Whether the graph is connected and has no loop: one edge fewer than it has variables.</summary>
    public bool IsTree()
    {
        if (_ends.Length != Count - 1)
        {
            return false;
        }
        bool[] reached = new bool[Count];
        reached[0] = true;
        List<int> stack = [0];
        while (stack.Count > 0)
        {
            int i = stack[^1];
            stack.RemoveAt(stack.Count - 1);
            foreach (int m in _incoming[i])
            {
                if (!reached[Source[m]])
                {
                    reached[Source[m]] = true;
                    stack.Add(Source[m]);
                }
            }
        }
        return reached.All(seen => seen);
    }

    /// <summary>
    /// The first sweep: every variable below i sends towards i, then i sends towards the root.
    /// `towards` is the message i sends upwards, or -1 at the root.
    /// </summary>
    public void Collect(int i, int towards)
    {
        foreach (int m in _incoming[i])
        {
            if (towards == -1 || m != (towards ^ 1)) // not the message from above
            {
                Collect(Source[m], m);
            }
        }
        if (towards != -1)
        {
            Send(towards);
            Graph.MarkEdge(Source[towards], Target[towards], "path");
        }
    }

    /// <summary>
    /// The second sweep: i sends to every variable below it, and they pass it on downwards.
    /// `towards` is the message i sent upwards in the first sweep, or -1 at the root.
    /// </summary>
    public void Distribute(int i, int towards)
    {
        foreach (int m in _incoming[i])
        {
            if (towards == -1 || m != (towards ^ 1))
            {
                int down = m ^ 1; // the answer to the message that came up this edge
                Send(down);
                Graph.MarkEdge(i, Target[down], "path");
                Distribute(Target[down], m);
            }
        }
    }

    /// <summary>The true probability that each variable is 1, by adding up all 2^n assignments.</summary>
    public double[] Exact()
    {
        double total = 0.0;
        double[] ones = new double[Count];
        for (int assignment = 0; assignment < 1 << Count; assignment++)
        {
            double weight = 1.0;
            for (int i = 0; i < Count; i++)
            {
                weight *= Evidence[i][(assignment >> i) & 1];
            }
            for (int e = 0; e < _ends.Length; e++)
            {
                weight *= _table[e][(assignment >> _ends[e].U) & 1][(assignment >> _ends[e].V) & 1];
            }
            total += weight;
            for (int i = 0; i < Count; i++)
            {
                if (((assignment >> i) & 1) == 1)
                {
                    ones[i] += weight;
                }
            }
        }
        return [.. ones.Select(weight => weight / total)];
    }

    /// <summary>
    /// Repeat the message update on every edge, all messages at once from the round before, until
    /// no message moves by more than `tolerance`. Returns the rounds run, or -1 if it never settled.
    /// </summary>
    public static int Loopy(BeliefPropagation model, int maxRounds, double tolerance, int watch, double truth, Tracer t)
    {
        TracedPlot chart = t.Plot("belief", ["loopy belief", "exact"], "round", $"P({model.Graph.Label(watch)} = 1)");
        chart.Add("loopy belief", 0, model.Belief(watch)[1]);
        chart.Add("exact", 0, truth);
        for (int round = 1; round <= maxRounds; round++)
        {
            t.Set("round", round);
            double[][] fresh = new double[model.Message.Length][];
            for (int m = 0; m < fresh.Length; m++)
            {
                fresh[m] = model.Computed(m, model.Message);
            }
            double change = 0.0;
            for (int m = 0; m < fresh.Length; m++)
            {
                double moved = fresh[m][1] - model.Message[m][1];
                if (moved < 0.0)
                {
                    moved = -moved;
                }
                if (moved > change)
                {
                    change = moved;
                }
                string text = TwoPlaces(fresh[m][1]);
                if (round == 1 || text != TwoPlaces(model.Message[m][1]))
                {
                    model.Graph.LabelEdge(model.Source[m], model.Target[m], text);
                }
            }
            model.Message = fresh;
            model.ShowBeliefs();
            chart.Add("loopy belief", round, model.Belief(watch)[1]);
            chart.Add("exact", round, truth);
            if (change < tolerance)
            {
                return round;
            }
        }
        return -1;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Message sent");
        t.Legend("done", "Agrees with the exact answer");
        t.Legend("target", "Differs from the exact answer");
        List<string> names = [.. input.GetProperty("variables").EnumerateArray()
            .Select(variable => variable.GetProperty("label").GetString()!)];
        List<int[]> arcs = [];
        foreach (JsonElement edge in input.GetProperty("edges").EnumerateArray())
        {
            arcs.Add([edge[0].GetInt32(), edge[1].GetInt32()]);
            arcs.Add([edge[1].GetInt32(), edge[0].GetInt32()]);
        }
        TracedGraph graph = t.Graph("model",
            JsonSerializer.SerializeToElement(new { directed = true, nodes = input.GetProperty("variables"), edges = arcs }));
        var model = new BeliefPropagation(input.GetProperty("evidence"), input.GetProperty("edges"), graph);
        TracedGrid table = t.Table("marginals", names, ["evidence", "belief", "exact"]);
        for (int i = 0; i < model.Count; i++)
        {
            table.SetText(i, 0, CellText(Normalised(model.Evidence[i])[1]));
        }
        double[] truth = model.Exact();
        string summary;
        if (model.IsTree())
        {
            t.Note($"The graph is a tree. First sweep: every variable sends towards {names[0]}, leaves first");
            model.Collect(0, -1);
            t.Note($"Second sweep: {names[0]} sends back out, and each variable passes it on");
            model.Distribute(0, -1);
            model.ShowBeliefs();
            summary = "Two sweeps, one message each way on every edge";
        }
        else
        {
            t.Note("The graph has a loop, so no order of sending finishes the job. Every edge starts with "
                + "0.50 each way and all messages are updated together, round after round");
            int maxRounds = input.GetProperty("max_rounds").GetInt32();
            int watch = input.GetProperty("watch").GetInt32();
            int rounds = Loopy(model, maxRounds, input.GetProperty("tolerance").GetDouble(), watch, truth[watch], t);
            summary = rounds != -1
                ? $"The messages settled after {rounds} rounds"
                : $"The messages were still moving after {maxRounds} rounds";
        }
        double worst = 0.0;
        for (int i = 0; i < model.Count; i++)
        {
            double belief = model.Belief(i)[1];
            table.SetText(i, 1, CellText(belief));
            table.SetText(i, 2, CellText(truth[i]));
            double gap = belief > truth[i] ? belief - truth[i] : truth[i] - belief;
            table.Mark(i, 1, gap < 0.0005 ? "done" : "target");
            if (gap > worst)
            {
                worst = gap;
            }
        }
        int assignments = 1 << model.Count;
        if (worst < 0.0005)
        {
            t.Note($"{summary}. Every belief equals the marginal found by adding up all {assignments} assignments");
        }
        else if (worst < 0.01)
        {
            t.Note($"{summary}. Every belief is within 0.01 of the marginal found by adding up all "
                + $"{assignments} assignments: close, but not exact");
        }
        else
        {
            t.Note($"{summary}. The beliefs are off by up to {TwoPlaces(worst)} from the marginals found by "
                + $"adding up all {assignments} assignments");
        }
    }
}
