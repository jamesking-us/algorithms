// Dijkstra's algorithm: cheapest routes from one source when no edge weight is negative.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class Dijkstra
{
    /// <summary>Return the cost of the cheapest route from source to each node (infinity if none).</summary>
    public static double[] ShortestPaths(TracedGraph g, Tracer t, int source)
    {
        double[] dist = Enumerable.Repeat(double.PositiveInfinity, g.Size).ToArray();
        int[] parent = Enumerable.Repeat(-1, g.Size).ToArray();
        bool[] done = new bool[g.Size];
        TracedPriorityQueue frontier = t.PriorityQueue("frontier", of: "g");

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
                double candidate = dist[u] + g.Weight(u, v);
                if (candidate < dist[v])
                {
                    if (parent[v] != -1)
                    {
                        g.MarkEdge(parent[v], v, "idle");
                    }
                    dist[v] = candidate;
                    parent[v] = u;
                    g.SetValue(v, candidate);
                    g.MarkEdge(u, v, "tree");
                    g.MarkNode(v, "frontier");
                    frontier.Push(v, candidate);
                }
            }
            g.MarkNode(u, "done");
        }
        return dist;
    }

    public static void Run(JsonElement input, Tracer t) =>
        ShortestPaths(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("source").GetInt32());
}
