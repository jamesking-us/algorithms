// Bellman-Ford: cheapest routes from one source when edge weights may be negative.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class BellmanFord
{
    /// <summary>
    /// Return the cost of the cheapest route from source to each node (infinity if none),
    /// or null if a negative cycle can be reached from source.
    /// </summary>
    public static double[]? ShortestPaths(TracedGraph g, Tracer t, int source)
    {
        int n = g.Size;
        double[] dist = Enumerable.Repeat(double.PositiveInfinity, n).ToArray();
        int[] parent = Enumerable.Repeat(-1, n).ToArray();

        dist[source] = 0;
        g.SetValue(source, 0);
        g.MarkNode(source, "frontier");

        for (int number = 1; number <= n; number++)
        {
            t.Set("pass", number);
            bool improved = false;
            foreach (var (u, v, weight) in g.Edges)
            {
                g.Inspect(u, v);
                if (dist[u] + weight < dist[v])
                {
                    if (number == n)
                    {
                        // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
                        parent[v] = u;
                        MarkNegativeCycle(g, v, parent);
                        t.Note("Negative cycle: every trip round it lowers the cost, so no cheapest route exists");
                        return null;
                    }
                    if (double.IsPositiveInfinity(dist[v]))
                    {
                        g.MarkNode(v, "frontier");
                    }
                    if (parent[v] != u)
                    {
                        if (parent[v] != -1)
                        {
                            g.MarkEdge(parent[v], v, "idle");
                        }
                        g.MarkEdge(u, v, "tree");
                        parent[v] = u;
                    }
                    dist[v] = dist[u] + weight;
                    g.SetValue(v, dist[v]);
                    improved = true;
                }
            }
            if (!improved)
            {
                break; // a whole pass changed nothing, so no later pass can either
            }
        }

        for (int v = 0; v < n; v++)
        {
            if (dist[v] < double.PositiveInfinity)
            {
                g.MarkNode(v, "done");
            }
        }
        return dist;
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

    public static void Run(JsonElement input, Tracer t) =>
        ShortestPaths(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("source").GetInt32());
}
