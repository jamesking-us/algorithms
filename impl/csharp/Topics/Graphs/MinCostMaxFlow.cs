// Minimum-cost maximum flow: keep sending flow along the cheapest path that still has room.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class MinCostMaxFlow
{
    /// <summary>A directed graph whose edge weights are costs per unit of flow, with a capacity and a flow on each edge.</summary>
    private sealed class CostNetwork
    {
        private readonly TracedGraph _g;

        public readonly List<int> Tail = [];
        public readonly List<int> Head = [];
        public readonly List<int> Cost = [];
        public readonly List<int> Capacity;
        public readonly List<int> FlowOn = [];

        public CostNetwork(TracedGraph g, List<int> capacity)
        {
            _g = g;
            Capacity = [.. capacity];
            foreach (var (u, v, w) in g.Edges)
            {
                Tail.Add(u);
                Head.Add(v);
                Cost.Add((int)w);
                FlowOn.Add(0);
            }
            for (int k = 0; k < Capacity.Count; k++)
            {
                g.LabelEdge(Tail[k], Head[k], $"0/{Capacity[k]} ${Cost[k]}");
            }
        }

        /// <summary>Write flow/capacity and the cost on edge k, and colour it by how full it is.</summary>
        public void Show(int k)
        {
            _g.LabelEdge(Tail[k], Head[k], $"{FlowOn[k]}/{Capacity[k]} ${Cost[k]}");
            if (FlowOn[k] == Capacity[k])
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
        /// Bellman-Ford from the source over every direction that has room. Going forwards along an
        /// edge costs its cost; going backwards cancels flow and earns the cost back. Returns each
        /// node's cost from the source (meaningful where `reached` is set), the edge it was reached by,
        /// and the node at the far end of that edge (-1 where there is none).
        /// </summary>
        public (int[] Dist, int[] Via, int[] CameFrom) CheapestPaths(int source, bool[] reached)
        {
            int n = _g.Size;
            for (int u = 0; u < n; u++)
            {
                if (reached[u])
                {
                    reached[u] = false;
                    _g.SetValue(u, null);
                }
            }
            int[] dist = new int[n];
            int[] via = new int[n];
            int[] cameFrom = new int[n];
            Array.Fill(via, -1);
            Array.Fill(cameFrom, -1);
            reached[source] = true;
            _g.SetValue(source, 0);
            for (int round = 0; round < n - 1; round++)
            {
                bool changed = false;
                for (int k = 0; k < Capacity.Count; k++)
                {
                    foreach (bool forwards in new[] { true, false })
                    {
                        int u = forwards ? Tail[k] : Head[k];
                        int v = forwards ? Head[k] : Tail[k];
                        int price = forwards ? Cost[k] : -Cost[k];
                        int room = forwards ? Capacity[k] - FlowOn[k] : FlowOn[k];
                        if (room > 0 && reached[u] && (!reached[v] || dist[u] + price < dist[v]))
                        {
                            _g.Inspect(Tail[k], Head[k]);
                            reached[v] = true;
                            dist[v] = dist[u] + price;
                            via[v] = k;
                            cameFrom[v] = u;
                            _g.SetValue(v, dist[v]);
                            changed = true;
                        }
                    }
                }
                if (!changed)
                {
                    break;
                }
            }
            return (dist, via, cameFrom);
        }
    }

    /// <summary>Return the value of a maximum flow, the least total cost of any maximum flow, and the flow on each edge.</summary>
    public static (int Total, int Spent, List<int> Flow) Solve(TracedGraph g, Tracer t, List<int> capacity, int source, int sink)
    {
        var net = new CostNetwork(g, capacity);
        g.MarkNode(sink, "target");
        int total = 0;
        int spent = 0;
        t.Set("total flow", 0);
        t.Set("total cost", 0);
        bool[] reached = new bool[g.Size];

        var (dist, via, cameFrom) = net.CheapestPaths(source, reached);
        while (reached[sink])
        {
            // Walk back from the sink: each step is (edge, the node the flow leaves).
            var steps = new List<(int Edge, int From)>();
            int v = sink;
            while (v != source)
            {
                steps.Add((via[v], cameFrom[v]));
                v = cameFrom[v];
            }
            steps.Reverse();

            int bottleneck = steps.Min(step =>
                step.From == net.Tail[step.Edge] ? net.Capacity[step.Edge] - net.FlowOn[step.Edge] : net.FlowOn[step.Edge]);
            foreach (var (k, _) in steps)
            {
                g.MarkEdge(net.Tail[k], net.Head[k], "path");
            }
            t.Set("path cost", dist[sink]);
            t.Set("bottleneck", bottleneck);
            foreach (var (k, u) in steps)
            {
                if (net.Tail[k] != u)
                {
                    t.Note($"The path runs backwards along {g.Label(net.Tail[k])} → {g.Label(net.Head[k])}: "
                        + $"{bottleneck} of that edge's flow is taken off it, and its cost of {net.Cost[k]} a unit is refunded");
                    net.FlowOn[k] -= bottleneck;
                }
                else
                {
                    net.FlowOn[k] += bottleneck;
                }
                net.Show(k);
            }
            total += bottleneck;
            spent += bottleneck * dist[sink];
            t.Set("total flow", total);
            t.Set("total cost", spent);
            (dist, via, cameFrom) = net.CheapestPaths(source, reached);
        }

        t.Note("No path with room is left: the flow is as large as it can be, and no maximum flow costs less");
        return (total, spent, net.FlowOn);
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(t.Graph("g", input.GetProperty("graph")), t,
            input.GetProperty("capacity").EnumerateArray().Select(c => c.GetInt32()).ToList(),
            input.GetProperty("source").GetInt32(), input.GetProperty("sink").GetInt32());
}
