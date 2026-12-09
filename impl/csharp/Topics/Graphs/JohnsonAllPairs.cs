// Johnson's algorithm: all-pairs shortest paths on a sparse graph, by making every weight non-negative and
// running Dijkstra from each node.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class JohnsonAllPairs
{
    private const int W = 0, NewW = 1; // the two rows of the weights table

    /// <summary>
    /// Bellman-Ford from the new node q: return h, the cost of the cheapest route from q to each node.
    /// Returns null if the graph has a negative cycle. q reaches every node, so every h is known.
    /// </summary>
    private static int[]? Potentials(TracedGraph g, Tracer t, int q)
    {
        int n = g.Size;
        int[] h = new int[n];
        bool[] reached = new bool[n];
        int[] parent = Enumerable.Repeat(-1, n).ToArray();
        reached[q] = true;
        g.SetValue(q, 0);
        g.MarkNode(q, "active");

        for (int number = 1; number <= n; number++)
        {
            t.Set("pass", number);
            bool improved = false;
            foreach (var (u, v, cost) in g.Edges)
            {
                int weight = (int)cost;
                g.Inspect(u, v);
                if (reached[u] && (!reached[v] || h[u] + weight < h[v]))
                {
                    parent[v] = u;
                    if (number == n)
                    {
                        // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
                        MarkNegativeCycle(g, v, parent);
                        t.Note("Negative cycle: every trip round it lowers the cost, so shortest paths do not exist");
                        return null;
                    }
                    reached[v] = true;
                    h[v] = h[u] + weight;
                    g.SetValue(v, h[v]);
                    improved = true;
                }
            }
            if (!improved)
            {
                break; // a whole pass changed nothing, so no later pass can either
            }
        }
        g.MarkNode(q, "rejected"); // q has done its work
        return h;
    }

    /// <summary>Walk back from v along the edges that set each cost; after n steps the walk is inside the cycle.</summary>
    private static void MarkNegativeCycle(TracedGraph g, int v, int[] parent)
    {
        int start = v;
        for (int step = 0; step < g.Size; step++)
        {
            start = parent[start];
        }
        int node = start;
        do
        {
            g.MarkNode(node, "path");
            g.MarkEdge(parent[node], node, "path");
            node = parent[node];
        }
        while (node != start);
    }

    /// <summary>
    /// Return the cost of the cheapest route from source to each node, or -1 where there is none.
    /// No weight may be negative.
    /// </summary>
    private static int[] Dijkstra(TracedGraph g, TracedPriorityQueue frontier, int source)
    {
        int[] dist = Enumerable.Repeat(-1, g.Size).ToArray();
        bool[] done = new bool[g.Size];

        dist[source] = 0;
        g.SetValue(source, 0);
        g.MarkNode(source, "frontier");
        frontier.Push(source, 0);

        while (!frontier.IsEmpty)
        {
            int u = frontier.Pop();
            if (done[u])
            {
                continue; // a stale entry: u was settled earlier by a cheaper route
            }
            done[u] = true;
            g.MarkNode(u, "active");
            foreach (int v in g.Neighbors(u))
            {
                int candidate = dist[u] + (int)g.Weight(u, v);
                if (dist[v] == -1 || candidate < dist[v])
                {
                    dist[v] = candidate;
                    g.SetValue(v, candidate);
                    g.MarkNode(v, "frontier");
                    frontier.Push(v, candidate);
                }
            }
            g.MarkNode(u, "done");
        }
        return dist;
    }

    /// <summary>
    /// Return the cost of the cheapest route from each node to each node (null where there is none).
    /// <paramref name="graph"/> is a directed graph in the standard input shape; its weights may be
    /// negative. Returns null if it has a negative cycle.
    /// </summary>
    public static int?[,]? AllPairs(JsonElement graph, JsonElement newNode, Tracer t)
    {
        List<JsonElement> nodes = graph.GetProperty("nodes").EnumerateArray().ToList();
        int n = nodes.Count;
        var edges = new List<(int U, int V, int Weight)>();
        foreach (JsonElement edge in graph.GetProperty("edges").EnumerateArray())
        {
            edges.Add((edge[0].GetInt32(), edge[1].GetInt32(), edge[2].GetInt32()));
        }

        // 1. Add a node with an edge of weight 0 to every other node, and measure from it.
        TracedGraph g = t.Graph("g", WithNewNode(nodes, edges, newNode));
        int[]? h = Potentials(g, t, n);
        if (h is null)
        {
            return null;
        }

        // 2. Reweight: an edge u → v gains h(u) and loses h(v). No weight is negative afterwards.
        if (h.Take(n).All(value => value == 0))
        {
            t.Note("No edge is negative, so every h is 0 and reweighting changes nothing");
        }
        TracedGrid weights = t.Table("weights", ["w", "w'"], edges.Select(e => $"{g.Label(e.U)}→{g.Label(e.V)}").ToList());
        var newEdges = new List<int[]>();
        for (int k = 0; k < edges.Count; k++)
        {
            var (u, v, weight) = edges[k];
            weights.Set(W, k, weight);
            weights.Set(NewW, k, weight + h[u] - h[v]);
            newEdges.Add([u, v, weight + h[u] - h[v]]);
        }
        TracedGraph reweighted = t.Graph("reweighted", GraphSpec(nodes, newEdges));

        // 3. Dijkstra from every node of the reweighted graph, and take the change back out of each distance.
        TracedPriorityQueue frontier = t.PriorityQueue("frontier", of: "reweighted");
        List<string> labels = Enumerable.Range(0, n).Select(g.Label).ToList();
        TracedGrid dist = t.Table("dist", labels, labels); // row: from, column: to
        var result = new int?[n, n];
        bool[] shown = new bool[n];
        for (int source = 0; source < n; source++)
        {
            t.Set("source", labels[source]);
            if (source == 1)
            {
                t.Note("The other sources run Dijkstra in the same way: from here on only its results are shown");
            }
            if (source >= 1)
            {
                t.Pause();
            }
            int[] reached = Dijkstra(reweighted, frontier, source);
            if (source >= 1)
            {
                t.Resume();
                for (int v = 0; v < n; v++)
                {
                    if (reached[v] != -1)
                    {
                        reweighted.SetValue(v, reached[v]);
                        if (!shown[v])
                        {
                            reweighted.MarkNode(v, "done");
                        }
                    }
                    else if (shown[v])
                    {
                        reweighted.SetValue(v, null);
                        reweighted.MarkNode(v, "idle");
                    }
                }
            }
            if (source == 0)
            {
                t.Note("Every route from u to v changed by the same amount, h(u) − h(v). "
                    + "Take it back out: distance = reweighted distance − h(u) + h(v)");
            }
            for (int v = 0; v < n; v++)
            {
                shown[v] = reached[v] != -1;
                if (reached[v] != -1)
                {
                    result[source, v] = reached[v] - h[source] + h[v];
                    dist.Set(source, v, reached[v] - h[source] + h[v]);
                }
            }
        }
        return result;
    }

    /// <summary>The graph and one more node, which has an edge of weight 0 to every other node.</summary>
    private static JsonElement WithNewNode(List<JsonElement> nodes, List<(int U, int V, int Weight)> edges, JsonElement newNode)
    {
        int n = nodes.Count;
        var all = new List<int[]>();
        for (int v = 0; v < n; v++)
        {
            all.Add([n, v, 0]);
        }
        all.AddRange(edges.Select(e => new[] { e.U, e.V, e.Weight }));
        return GraphSpec(nodes.Append(newNode), all);
    }

    /// <summary>A directed graph in the standard input shape, which is what the tracer builds graphs from.</summary>
    private static JsonElement GraphSpec(IEnumerable<JsonElement> nodes, IEnumerable<int[]> edges) =>
        JsonSerializer.SerializeToElement(new { directed = true, nodes, edges });

    public static void Run(JsonElement input, Tracer t) =>
        AllPairs(input.GetProperty("graph"), input.GetProperty("new_node"), t);
}
