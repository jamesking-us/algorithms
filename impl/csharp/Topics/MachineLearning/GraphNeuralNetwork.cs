// Message passing in a graph network: every node repeatedly mixes its state with the mean of its neighbours'.
//
// One round is one layer. Each node collects the mean of its neighbours' states (the message), combines it
// with its own state through three weights shared by all nodes, and squashes the result with tanh. After k
// rounds a node's state depends on everything within k hops, and on nothing further away. A readout then
// labels each node by the sign of its state. The weights are given in the input: nothing is trained here.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class GraphNeuralNetwork
{
    /// <summary>The three numbers every node uses: for its own state, for the mean of its neighbours, and a bias.</summary>
    public sealed record Layer(double Own, double Neighbours, double Bias)
    {
        public double Update(double state, double message) => Fmath.Tanh(Own * state + Neighbours * message + Bias);
    }

    /// <summary>Each node's neighbours, in input order, for the rounds that are not shown edge by edge.</summary>
    public static List<int>[] NeighbourLists(TracedGraph graph)
    {
        var lists = new List<int>[graph.Size];
        for (int v = 0; v < graph.Size; v++)
        {
            lists[v] = [];
        }
        foreach (var (u, v, _) in graph.Edges)
        {
            lists[u].Add(v);
            lists[v].Add(u);
        }
        return lists;
    }

    /// <summary>One round. Every node reads the states of the round before; none sees a neighbour's new state.</summary>
    public static double[] MessageRound(TracedGraph graph, List<int>[] adjacent, Layer layer, double[] states, bool detailed)
    {
        double[] fresh = new double[graph.Size];
        for (int v = 0; v < graph.Size; v++)
        {
            double total = 0.0;
            if (detailed)
            {
                foreach (int u in graph.Neighbors(v))
                {
                    total += states[u];
                }
            }
            else
            {
                foreach (int u in adjacent[v])
                {
                    total += states[u];
                }
            }
            int count = adjacent[v].Count;
            double message = count > 0 ? total / count : 0.0;
            fresh[v] = layer.Update(states[v], message);
        }
        return fresh;
    }

    /// <summary>The class a state stands for: 0 or 1 by its sign, or -1 when it is too close to zero to call.</summary>
    public static int ReadOut(double state, double margin)
    {
        if (state > margin)
        {
            return 0;
        }
        if (state < -margin)
        {
            return 1;
        }
        return -1;
    }

    /// <summary>Write every node's state beside it and colour the node by what the readout would say now.</summary>
    private static void Show(TracedGraph graph, double[] states, int[] shown, double margin)
    {
        for (int v = 0; v < graph.Size; v++)
        {
            graph.SetValue(v, states[v]);
            int label = ReadOut(states[v], margin);
            if (label != shown[v])
            {
                graph.MarkNode(v, label == 0 ? "done" : label == 1 ? "target" : "idle");
                shown[v] = label;
            }
        }
    }

    /// <summary>The smallest and the largest state.</summary>
    private static (double Low, double High) Spread(double[] states)
    {
        double low = states[0];
        double high = states[0];
        foreach (double s in states)
        {
            if (s < low)
            {
                low = s;
            }
            if (s > high)
            {
                high = s;
            }
        }
        return (low, high);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph graph = t.Graph("graph", input.GetProperty("graph"));
        JsonElement weights = input.GetProperty("weights");
        var layer = new Layer(weights.GetProperty("self").GetDouble(), weights.GetProperty("neighbours").GetDouble(),
            weights.GetProperty("bias").GetDouble());
        double margin = input.GetProperty("margin").GetDouble();
        double[] states = input.GetProperty("features").EnumerateArray().Select(x => x.GetDouble()).ToArray();
        int[] truth = input.GetProperty("truth").EnumerateArray().Select(x => x.GetInt32()).ToArray();
        List<int>[] adjacent = NeighbourLists(graph);
        t.Legend("done", "Class A");
        t.Legend("target", "Class B");
        TracedPlot chart = t.Plot("states", ["largest", "smallest"], "round", "state");

        int[] shown = Enumerable.Repeat(-1, graph.Size).ToArray();
        t.Set("round", 0);
        Show(graph, states, shown, margin);
        var (low, high) = Spread(states);
        chart.Add("largest", 0, high);
        chart.Add("smallest", 0, low);

        int rounds = input.GetProperty("rounds").GetInt32();
        int detail = input.GetProperty("detail").GetInt32();
        for (int r = 1; r <= rounds; r++)
        {
            t.Set("round", r);
            states = MessageRound(graph, adjacent, layer, states, r <= detail);
            if (r == detail && rounds > detail)
            {
                t.Note("Later rounds repeat exactly these steps: from here on only the new states are shown");
            }
            Show(graph, states, shown, margin);
            (low, high) = Spread(states);
            chart.Add("largest", r, high);
            chart.Add("smallest", r, low);
            t.Set("spread", high - low);
        }

        int correct = 0;
        int undecided = 0;
        for (int v = 0; v < graph.Size; v++)
        {
            int label = ReadOut(states[v], margin);
            if (label == -1)
            {
                undecided++;
            }
            else if (label == truth[v])
            {
                correct++;
            }
        }
        t.Set("correct", correct);
        t.Set("undecided", undecided);
        int wrong = graph.Size - correct - undecided;
        if (undecided > 0)
        {
            t.Note($"After {rounds} rounds {undecided} nodes are still undecided: nothing has reached them, or it has faded");
        }
        else if (wrong > 0)
        {
            t.Note($"After {rounds} rounds the states are nearly equal and {wrong} nodes carry the other community's label");
        }
        else
        {
            t.Note($"After {rounds} rounds every node carries its own community's label");
        }
    }
}
