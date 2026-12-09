// Edmonds-Karp maximum flow: keep pushing flow along the shortest path that still has room.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class EdmondsKarpMaxFlow
{
    private const int Flow = 0, Capacity = 1; // the two rows of the table

    /// <summary>A directed graph whose edge weights are capacities, and the flow currently on each edge.</summary>
    private sealed class FlowNetwork
    {
        private readonly TracedGraph _g;
        private readonly TracedGrid _table;
        private readonly List<int>[] _touching; // the edges into and out of each node

        public readonly List<int> Tail = [];
        public readonly List<int> Head = [];
        public readonly List<int> CapacityOf = [];
        public readonly List<int> FlowOn = [];

        public FlowNetwork(TracedGraph g, Tracer t)
        {
            _g = g;
            var names = new List<string>();
            foreach (var (u, v, c) in g.Edges)
            {
                Tail.Add(u);
                Head.Add(v);
                CapacityOf.Add((int)c);
                FlowOn.Add(0);
                names.Add($"{g.Label(u)}→{g.Label(v)}");
            }
            _table = t.Table("edges", ["flow", "limit"], names);
            _touching = new List<int>[g.Size];
            for (int u = 0; u < g.Size; u++)
            {
                _touching[u] = [];
            }
            for (int k = 0; k < CapacityOf.Count; k++)
            {
                _table.Set(Capacity, k, CapacityOf[k]);
                _table.Set(Flow, k, 0);
                _g.LabelEdge(Tail[k], Head[k], $"0/{CapacityOf[k]}");
                _touching[Tail[k]].Add(k);
                _touching[Head[k]].Add(k);
            }
        }

        public int OtherEnd(int k, int u) => Tail[k] == u ? Head[k] : Tail[k];

        /// <summary>How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards.</summary>
        public int Room(int k, int u) => Tail[k] == u ? CapacityOf[k] - FlowOn[k] : FlowOn[k];

        /// <summary>
        /// Breadth-first search using only edges with room. Returns, for every node reached, the edge it
        /// was reached by (-1 for the source and for nodes not reached). The search stops as soon as it
        /// reaches the sink.
        /// </summary>
        public int[] Search(int source, int sink)
        {
            int[] via = new int[_g.Size];
            Array.Fill(via, -1);
            List<int> queue = [source];
            for (int next = 0; next < queue.Count; next++)
            {
                int u = queue[next];
                foreach (int k in _touching[u])
                {
                    int v = OtherEnd(k, u);
                    if (Room(k, u) > 0 && v != source && via[v] == -1)
                    {
                        _g.Inspect(Tail[k], Head[k]);
                        via[v] = k;
                        queue.Add(v);
                        if (v == sink)
                        {
                            return via;
                        }
                    }
                }
            }
            return via;
        }

        /// <summary>Send `amount` more out of u along edge k. Against the edge's direction, that removes flow.</summary>
        public void Push(int k, int u, int amount)
        {
            FlowOn[k] += Tail[k] == u ? amount : -amount;
            _table.Set(Flow, k, FlowOn[k]);
            _g.LabelEdge(Tail[k], Head[k], $"{FlowOn[k]}/{CapacityOf[k]}");
            if (FlowOn[k] == CapacityOf[k])
            {
                _g.MarkEdge(Tail[k], Head[k], "rejected"); // full: no room left forwards
            }
            else if (FlowOn[k] > 0)
            {
                _g.MarkEdge(Tail[k], Head[k], "visited");
            }
            else
            {
                _g.MarkEdge(Tail[k], Head[k], "idle");
            }
        }
    }

    /// <summary>
    /// Return the value of a maximum flow, the flow on each edge, and which nodes are on the source's
    /// side of a minimum cut.
    /// </summary>
    public static (int Total, List<int> Flow, bool[] SourceSide) MaxFlow(TracedGraph g, Tracer t, int source, int sink)
    {
        var net = new FlowNetwork(g, t);
        g.MarkNode(sink, "target");
        int total = 0;
        t.Set("total flow", 0);

        int[] via = net.Search(source, sink);
        while (via[sink] != -1)
        {
            // Walk back from the sink to recover the path: each step is (edge, the node the flow leaves).
            var steps = new List<(int Edge, int From)>();
            int v = sink;
            while (v != source)
            {
                int u = net.OtherEnd(via[v], v);
                steps.Add((via[v], u));
                v = u;
            }
            steps.Reverse();

            int bottleneck = steps.Min(step => net.Room(step.Edge, step.From));
            foreach (var (k, _) in steps)
            {
                g.MarkEdge(net.Tail[k], net.Head[k], "path");
            }
            t.Set("bottleneck", bottleneck);
            foreach (var (k, u) in steps)
            {
                if (net.Tail[k] != u)
                {
                    t.Note($"The path runs backwards along {g.Label(net.Tail[k])} → {g.Label(net.Head[k])}: "
                        + $"{bottleneck} of that edge's flow is sent another way");
                }
                net.Push(k, u, bottleneck);
            }
            total += bottleneck;
            t.Set("total flow", total);
            via = net.Search(source, sink);
        }

        t.Note("The search no longer reaches the sink. What it did reach is the source's side of a minimum cut");
        bool[] sourceSide = new bool[g.Size];
        for (int u = 0; u < g.Size; u++)
        {
            sourceSide[u] = u == source || via[u] != -1;
            if (sourceSide[u])
            {
                g.MarkNode(u, "visited");
            }
        }
        int cut = 0;
        for (int k = 0; k < net.CapacityOf.Count; k++)
        {
            if (sourceSide[net.Tail[k]] && !sourceSide[net.Head[k]])
            {
                g.MarkEdge(net.Tail[k], net.Head[k], "target");
                cut += net.CapacityOf[k];
            }
        }
        t.Set("cut capacity", cut);
        return (total, net.FlowOn, sourceSide);
    }

    public static void Run(JsonElement input, Tracer t) =>
        MaxFlow(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("source").GetInt32(), input.GetProperty("sink").GetInt32());
}
