// Shortest Path Faster Algorithm: Bellman-Ford that relaxes only the edges out of nodes whose cost just went down.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class Spfa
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
        int[] edgesOnRoute = new int[n]; // how many edges the route that set each cost has
        TracedGrid hops = t.Table("hops", ["edges"], Enumerable.Range(0, n).Select(g.Label).ToList());
        TracedQueue queue = t.Queue("queue", of: "g");
        bool[] waiting = new bool[n]; // whether the node is in the queue

        dist[source] = 0;
        g.SetValue(source, 0);
        hops.Set(0, source, 0);
        g.MarkNode(source, "frontier");
        queue.Push(source);
        waiting[source] = true;
        int relaxations = 0;

        while (!queue.IsEmpty)
        {
            int u = queue.Pop();
            waiting[u] = false;
            g.MarkNode(u, "active");
            foreach (int v in g.Neighbors(u))
            {
                double weight = g.Weight(u, v);
                if (dist[u] + weight < dist[v])
                {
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
                    edgesOnRoute[v] = edgesOnRoute[u] + 1;
                    hops.Set(0, v, edgesOnRoute[v]);
                    relaxations++;
                    t.Set("relaxations", relaxations);
                    if (edgesOnRoute[v] >= n)
                    {
                        // A route with n edges visits some node twice, and going round that cycle made it cheaper.
                        MarkNegativeCycle(g, v, parent);
                        t.Note("Negative cycle: a route of as many edges as there are nodes got cheaper by going round a loop");
                        return null;
                    }
                    if (!waiting[v])
                    {
                        queue.Push(v);
                        waiting[v] = true;
                        g.MarkNode(v, "frontier");
                    }
                }
            }
            g.MarkNode(u, "visited");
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
