// Activation patching: find which parts of a network carry a behaviour by transplanting activations between two runs.
//
// The network is run on a clean input and on a corrupted input that changes its answer. Then, for one
// component at a time, the corrupted run is repeated with that component's activation overwritten by its
// value from the clean run. How far the output moves back towards the clean output is that component's
// share of the behaviour, on this pair of inputs. The network is small and fixed: its weights are the input.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class ActivationPatching
{
    /// <summary>A feed-forward network given as a graph: an edge u -> v with weight w feeds w times u's
    /// activation into v. Nodes are listed so that every edge runs forward. A node with no incoming edge is an
    /// input. Every other node adds up what its edges bring and applies ReLU, except the last node, the output,
    /// which only adds.</summary>
    public sealed class Network
    {
        public int Size { get; }
        public List<(int From, double Weight)>[] Incoming { get; }
        public List<int> Inputs { get; } = [];
        public int Output { get; }

        public Network(TracedGraph graph)
        {
            Size = graph.Size;
            Incoming = new List<(int From, double Weight)>[Size];
            for (int v = 0; v < Size; v++)
            {
                Incoming[v] = [];
            }
            foreach (var (u, v, weight) in graph.Edges)
            {
                Incoming[v].Add((u, weight));
            }
            for (int v = 0; v < Size; v++)
            {
                if (Incoming[v].Count == 0)
                {
                    Inputs.Add(v);
                }
            }
            Output = Size - 1;
        }

        /// <summary>The units that can be patched: everything between the inputs and the output.</summary>
        public List<int> Components()
        {
            var units = new List<int>();
            for (int v = 0; v < Size; v++)
            {
                if (Incoming[v].Count > 0 && v != Output)
                {
                    units.Add(v);
                }
            }
            return units;
        }

        /// <summary>Every node's activation for the given input values. A patched node takes the given value
        /// instead.</summary>
        public double[] Run(double[] values, Dictionary<int, double> patch)
        {
            double[] activation = new double[Size];
            for (int k = 0; k < Inputs.Count; k++)
            {
                activation[Inputs[k]] = values[k];
            }
            for (int v = 0; v < Size; v++)
            {
                if (patch.TryGetValue(v, out double held))
                {
                    activation[v] = held;
                }
                else if (Incoming[v].Count > 0)
                {
                    double total = 0.0;
                    foreach (var (u, weight) in Incoming[v])
                    {
                        total += weight * activation[u];
                    }
                    activation[v] = v == Output || total > 0.0 ? total : 0.0;
                }
            }
            return activation;
        }
    }

    /// <summary>Show a run node by node: each node's incoming edges light up, then its activation appears.</summary>
    private static void ShowForward(Network network, TracedGraph graph, double?[] shown, double[] activation)
    {
        for (int v = 0; v < network.Size; v++)
        {
            foreach (var (u, _) in network.Incoming[v])
            {
                graph.Inspect(u, v);
            }
            graph.SetValue(v, activation[v]);
            shown[v] = activation[v];
        }
    }

    /// <summary>Put a run's activations beside the nodes, touching only those that differ from what is on screen.</summary>
    private static void Display(TracedGraph graph, double?[] shown, double[] activation)
    {
        for (int v = 0; v < activation.Length; v++)
        {
            if (shown[v] is null || shown[v] != activation[v])
            {
                graph.SetValue(v, activation[v]);
                shown[v] = activation[v];
            }
        }
    }

    /// <summary>A share as a whole percentage, rounded half away from zero.</summary>
    public static int Percent(double share)
    {
        double scaled = share * 100.0;
        return scaled >= 0.0 ? (int)(scaled + 0.5) : -(int)(-scaled + 0.5);
    }

    /// <summary>Re-run the corrupted input with these units held at their clean values; record the share restored.</summary>
    private static int PatchAndMeasure(Network network, TracedGraph graph, TracedGrid table, int row, List<int> units,
        double[] clean, double[] corrupted, double[] corruptedInput, double?[] shown)
    {
        var patch = new Dictionary<int, double>();
        foreach (int v in units)
        {
            graph.MarkNode(v, "pivot");
            patch[v] = clean[v];
        }
        double[] patched = network.Run(corruptedInput, patch);
        Display(graph, shown, patched);
        int output = network.Output;
        table.SetReal(row, 2, patched[output]);
        int restored = Percent((patched[output] - corrupted[output]) / (clean[output] - corrupted[output]));
        table.Set(row, 3, restored);
        foreach (int v in units)
        {
            graph.MarkNode(v, "idle");
        }
        Display(graph, shown, corrupted);
        return restored;
    }

    private static double[] Numbers(JsonElement list) => list.EnumerateArray().Select(x => x.GetDouble()).ToArray();

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph graph = t.Graph("network", input.GetProperty("network"));
        var network = new Network(graph);
        t.Legend("pivot", "Patched");
        List<int> components = network.Components();
        List<List<int>> groups = input.GetProperty("together").EnumerateArray()
            .Select(group => group.EnumerateArray().Select(v => v.GetInt32()).ToList()).ToList();
        List<string> rows = components.Select(graph.Label).ToList();
        foreach (List<int> group in groups)
        {
            rows.Add(string.Join("+", group.Select(graph.Label)));
        }
        TracedGrid table = t.Table("patching", rows, ["clean", "corrupted", "output", "restored %"]);
        double?[] shown = new double?[network.Size];
        int output = network.Output;

        double[] clean = network.Run(Numbers(input.GetProperty("clean")), []);
        ShowForward(network, graph, shown, clean);
        for (int k = 0; k < components.Count; k++)
        {
            table.SetReal(k, 0, clean[components[k]]);
        }
        t.Set("clean output", clean[output]);

        t.Note("The corrupted input: only the activations that change are rewritten");
        double[] corruptedInput = Numbers(input.GetProperty("corrupted"));
        double[] corrupted = network.Run(corruptedInput, []);
        Display(graph, shown, corrupted);
        for (int k = 0; k < components.Count; k++)
        {
            table.SetReal(k, 1, corrupted[components[k]]);
        }
        t.Set("corrupted output", corrupted[output]);
        if (clean[output] == corrupted[output])
        {
            t.Note("Both inputs give the same output: there is no difference for a patch to restore");
            return;
        }

        var single = new List<int>();
        for (int k = 0; k < components.Count; k++)
        {
            single.Add(PatchAndMeasure(network, graph, table, k, [components[k]], clean, corrupted, corruptedInput, shown));
        }
        int best = 0;
        for (int k = 0; k < components.Count; k++)
        {
            if (single[k] > single[best])
            {
                best = k;
            }
        }
        if (components.Count > 0)
        {
            t.Note($"Patching {rows[best]} alone restores {single[best]}% of the clean output");
        }
        for (int k = 0; k < groups.Count; k++)
        {
            int row = components.Count + k;
            int together = PatchAndMeasure(network, graph, table, row, groups[k], clean, corrupted, corruptedInput, shown);
            int apart = 0;
            foreach (int v in groups[k])
            {
                apart += single[components.IndexOf(v)];
            }
            t.Note($"Patched together, {rows[row]} restore {together}%; their single patches add up to {apart}%");
        }
    }
}
