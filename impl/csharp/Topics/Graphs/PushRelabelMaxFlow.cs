// Push-relabel maximum flow: flood the network from a raised source, then let each node pass its surplus downhill.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class PushRelabelMaxFlow
{
    private const int Height = 0, Excess = 1; // the two rows of the table

    /// <summary>
    /// A directed graph whose edge weights are capacities, with a height and an excess at each node.
    /// The flow on an edge may leave a node holding more than it passes on: that surplus is its excess.
    /// </summary>
    private sealed class Preflow
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly TracedGrid _table;
        private readonly int[] _current; // where each node resumes in its list of edges
        private bool _explained; // whether the note about returning flow to the source has been shown

        public readonly List<int> Tail = [];
        public readonly List<int> Head = [];
        public readonly List<int> CapacityOf = [];
        public readonly List<int> FlowOn = [];
        public readonly List<int>[] Touching; // the edges into and out of each node
        public readonly int[] HeightOf;
        public readonly int[] ExcessOf;
        public readonly TracedQueue Active;
        public readonly bool[] Queued;

        public Preflow(TracedGraph g, Tracer t)
        {
            _g = g;
            _t = t;
            foreach (var (u, v, c) in g.Edges)
            {
                Tail.Add(u);
                Head.Add(v);
                CapacityOf.Add((int)c);
                FlowOn.Add(0);
            }
            int n = g.Size;
            Touching = new List<int>[n];
            for (int u = 0; u < n; u++)
            {
                Touching[u] = [];
            }
            HeightOf = new int[n];
            ExcessOf = new int[n];
            _current = new int[n];
            _table = t.Table("nodes", ["height", "excess"], Enumerable.Range(0, n).Select(g.Label).ToList());
            Active = t.Queue("active", of: "g");
            Queued = new bool[n];
            for (int k = 0; k < CapacityOf.Count; k++)
            {
                g.LabelEdge(Tail[k], Head[k], $"0/{CapacityOf[k]}");
                Touching[Tail[k]].Add(k);
                Touching[Head[k]].Add(k);
            }
            for (int u = 0; u < n; u++)
            {
                _table.Set(Height, u, 0);
                _table.Set(Excess, u, 0);
            }
        }

        private int OtherEnd(int k, int u) => Tail[k] == u ? Head[k] : Tail[k];

        /// <summary>How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards.</summary>
        private int Room(int k, int u) => Tail[k] == u ? CapacityOf[k] - FlowOn[k] : FlowOn[k];

        /// <summary>Move `amount` of u's excess along edge k. Against the edge's direction, that removes flow.</summary>
        public void Push(int k, int u, int amount)
        {
            int v = OtherEnd(k, u);
            FlowOn[k] += Tail[k] == u ? amount : -amount;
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
            ExcessOf[u] -= amount;
            _table.Set(Excess, u, ExcessOf[u]);
            ExcessOf[v] += amount;
            _table.Set(Excess, v, ExcessOf[v]);
        }

        public void SetHeight(int u, int h)
        {
            HeightOf[u] = h;
            _table.Set(Height, u, h);
            _g.SetValue(u, h);
        }

        /// <summary>Raise u to one above its lowest neighbour that it can still send to.</summary>
        private void Relabel(int u)
        {
            int lowest = -1;
            foreach (int k in Touching[u])
            {
                int v = OtherEnd(k, u);
                if (Room(k, u) > 0 && (lowest == -1 || HeightOf[v] < lowest))
                {
                    lowest = HeightOf[v];
                }
            }
            SetHeight(u, lowest + 1);
        }

        public void Activate(int v)
        {
            if (!Queued[v])
            {
                Queued[v] = true;
                Active.Push(v);
                _g.MarkNode(v, "frontier");
            }
        }

        /// <summary>Push u's excess downhill, one step at a time, raising u whenever nothing below it has room.</summary>
        public void Discharge(int u, int source, int sink)
        {
            _g.MarkNode(u, "active");
            while (ExcessOf[u] > 0)
            {
                if (_current[u] == Touching[u].Count)
                {
                    Relabel(u);
                    _current[u] = 0;
                    continue;
                }
                int k = Touching[u][_current[u]];
                int v = OtherEnd(k, u);
                if (Room(k, u) > 0)
                {
                    _g.Inspect(Tail[k], Head[k]);
                    if (HeightOf[u] == HeightOf[v] + 1)
                    {
                        if (v == source && !_explained)
                        {
                            _explained = true;
                            _t.Note($"{_g.Label(u)} is higher than the source: its surplus goes back where it came from");
                        }
                        Push(k, u, Math.Min(ExcessOf[u], Room(k, u)));
                        if (v != source && v != sink)
                        {
                            Activate(v);
                        }
                        continue;
                    }
                }
                _current[u]++;
            }
            _g.MarkNode(u, "idle");
        }
    }

    /// <summary>
    /// Return the value of a maximum flow, the flow on each edge, and which nodes are on the source's
    /// side of a minimum cut.
    /// </summary>
    public static (int Total, List<int> Flow, bool[] SourceSide) MaxFlow(TracedGraph g, Tracer t, int source, int sink)
    {
        var net = new Preflow(g, t);
        int n = g.Size;
        g.MarkNode(sink, "target");
        for (int u = 0; u < n; u++)
        {
            g.SetValue(u, 0);
        }
        net.SetHeight(source, n);
        foreach (int k in net.Touching[source])
        {
            if (net.Tail[k] == source)
            {
                net.Push(k, source, net.CapacityOf[k]); // fill every edge out of the source
                if (net.Head[k] != sink)
                {
                    net.Activate(net.Head[k]);
                }
            }
        }

        while (!net.Active.IsEmpty)
        {
            int u = net.Active.Pop();
            net.Queued[u] = false;
            net.Discharge(u, source, sink);
        }

        int total = net.ExcessOf[sink];
        t.Set("total flow", total);
        // Some height between 0 and n is empty, and flow never goes down more than one step:
        // nothing can cross that gap, so the nodes above it are the source's side of a minimum cut.
        int gap = 1;
        while (net.HeightOf.Contains(gap))
        {
            gap++;
        }
        t.Note($"No node has excess and none is at height {gap}. The nodes above that gap are the source's side of a minimum cut");
        bool[] sourceSide = new bool[n];
        for (int u = 0; u < n; u++)
        {
            sourceSide[u] = net.HeightOf[u] > gap;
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
