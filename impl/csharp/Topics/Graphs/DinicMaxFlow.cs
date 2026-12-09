// Dinic's maximum flow: layer the network by distance from the source, then fill every shortest path at once.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class DinicMaxFlow
{
    private const int Flow = 0, Capacity = 1; // the two rows of the table

    /// <summary>A directed graph whose edge weights are capacities, and the flow currently on each edge.</summary>
    private sealed class FlowNetwork
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly TracedGrid _table;
        private readonly List<int>[] _touching; // the edges into and out of each node
        private readonly int[] _nextEdge; // where each node resumes in its list of edges
        private readonly bool[] _deadEnd;
        private bool _explained; // whether the note about dead ends has been shown

        public readonly List<int> Tail = [];
        public readonly List<int> Head = [];
        public readonly List<int> CapacityOf = [];
        public readonly List<int> FlowOn = [];
        public readonly int[] Level; // how many edges from the source, or -1 if out of reach

        public FlowNetwork(TracedGraph g, Tracer t)
        {
            _g = g;
            _t = t;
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
                _touching[Tail[k]].Add(k);
                _touching[Head[k]].Add(k);
            }
            Level = new int[g.Size];
            Array.Fill(Level, -1);
            _nextEdge = new int[g.Size];
            _deadEnd = new bool[g.Size];
        }

        private int OtherEnd(int k, int u) => Tail[k] == u ? Head[k] : Tail[k];

        /// <summary>How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards.</summary>
        private int Room(int k, int u) => Tail[k] == u ? CapacityOf[k] - FlowOn[k] : FlowOn[k];

        /// <summary>Colour edge k by how full it is.</summary>
        private void Show(int k)
        {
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

        /// <summary>
        /// Breadth-first search using only edges with room: give every node it reaches its level.
        /// Returns whether the sink was reached, and stops there: nothing as far away as the sink
        /// can be on a shortest path to it. Each node's pointer goes back to its first edge.
        /// </summary>
        public bool FindLevels(int source, int sink)
        {
            int n = _g.Size;
            for (int u = 0; u < n; u++)
            {
                if (_deadEnd[u])
                {
                    _deadEnd[u] = false;
                    _g.MarkNode(u, "idle");
                }
            }
            bool[] shown = new bool[n];
            for (int u = 0; u < n; u++)
            {
                shown[u] = Level[u] != -1;
            }
            Array.Fill(Level, -1);
            Array.Fill(_nextEdge, 0);
            Level[source] = 0;
            _g.SetValue(source, 0);
            List<int> queue = [source];
            for (int next = 0; next < queue.Count && Level[sink] == -1; next++)
            {
                int u = queue[next];
                foreach (int k in _touching[u])
                {
                    int v = OtherEnd(k, u);
                    if (Room(k, u) > 0 && Level[v] == -1 && Level[sink] == -1)
                    {
                        _g.Inspect(Tail[k], Head[k]);
                        Level[v] = Level[u] + 1;
                        _g.SetValue(v, Level[v]);
                        queue.Add(v);
                    }
                }
            }
            for (int u = 0; u < n; u++)
            {
                if (shown[u] && Level[u] == -1)
                {
                    _g.SetValue(u, null); // reached in the last phase, out of reach now
                }
            }
            return Level[sink] != -1;
        }

        /// <summary>
        /// Depth-first search: send up to <paramref name="limit"/> from u to the sink along one path that
        /// gains a level at every step. Returns how much was sent. An edge that turns out to be useless is
        /// never looked at again in this phase, because the node's pointer has moved past it.
        /// </summary>
        public int Send(int u, int sink, int limit)
        {
            if (u == sink)
            {
                _t.Set("bottleneck", limit);
                return limit;
            }
            _t.Enter("send", [("node", _g.Label(u)), ("limit", limit)]);
            while (_nextEdge[u] < _touching[u].Count)
            {
                int k = _touching[u][_nextEdge[u]];
                int v = OtherEnd(k, u);
                if (Room(k, u) > 0 && Level[v] == Level[u] + 1 && !_deadEnd[v])
                {
                    _g.MarkEdge(Tail[k], Head[k], "path");
                    int sent = Send(v, sink, Math.Min(limit, Room(k, u)));
                    if (sent > 0)
                    {
                        Push(k, u, sent);
                        _t.Exit();
                        return sent; // the pointer stays: this edge may have room for the next path too
                    }
                    Show(k);
                    if (!_explained)
                    {
                        _explained = true;
                        _t.Note($"Nothing more can leave {_g.Label(v)} in this phase. {_g.Label(u)}'s pointer moves on, "
                            + $"so the phase never tries {_g.Label(Tail[k])} → {_g.Label(Head[k])} again");
                    }
                }
                _nextEdge[u]++;
            }
            if (Level[u] > 0)
            {
                _deadEnd[u] = true; // nothing more can leave u in this phase
                _g.MarkNode(u, "rejected");
            }
            _t.Exit();
            return 0;
        }

        /// <summary>Send `amount` more out of u along edge k. Against the edge's direction, that removes flow.</summary>
        private void Push(int k, int u, int amount)
        {
            if (Tail[k] != u)
            {
                _t.Note($"The path runs backwards along {_g.Label(Tail[k])} → {_g.Label(Head[k])}: "
                    + $"{amount} of that edge's flow is sent another way");
            }
            FlowOn[k] += Tail[k] == u ? amount : -amount;
            _table.Set(Flow, k, FlowOn[k]);
            Show(k);
        }
    }

    /// <summary>
    /// Return the value of a maximum flow, the flow on each edge, which nodes are on the source's side
    /// of a minimum cut, and the number of phases it took.
    /// </summary>
    public static (int Total, List<int> Flow, bool[] SourceSide, int Phases) MaxFlow(TracedGraph g, Tracer t, int source, int sink)
    {
        var net = new FlowNetwork(g, t);
        g.MarkNode(sink, "target");
        int total = 0;
        t.Set("total flow", 0);
        int everything = 0; // no flow can exceed what leaves the source
        for (int k = 0; k < net.CapacityOf.Count; k++)
        {
            if (net.Tail[k] == source)
            {
                everything += net.CapacityOf[k];
            }
        }

        int phases = 0;
        while (net.FindLevels(source, sink))
        {
            phases++;
            t.Set("phase", phases);
            // A blocking flow: keep sending along level-gaining paths until none is left.
            int sent = net.Send(source, sink, everything);
            while (sent > 0)
            {
                total += sent;
                t.Set("total flow", total);
                sent = net.Send(source, sink, everything);
            }
        }

        t.Note("The sink has no level: no path with room is left. The nodes with a level are the source's side of a minimum cut");
        bool[] sourceSide = new bool[g.Size];
        for (int u = 0; u < g.Size; u++)
        {
            sourceSide[u] = net.Level[u] != -1;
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
        return (total, net.FlowOn, sourceSide, phases);
    }

    public static void Run(JsonElement input, Tracer t) =>
        MaxFlow(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("source").GetInt32(), input.GetProperty("sink").GetInt32());
}
