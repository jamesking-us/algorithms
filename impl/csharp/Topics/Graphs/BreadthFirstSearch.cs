// Breadth-first search: visit nodes in order of their distance from the source.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class BreadthFirstSearch
{
    /// <summary>Return the number of edges on a shortest path from source to each node (-1 if none).</summary>
    public static int[] Search(TracedGraph g, Tracer t, int source)
    {
        int[] dist = Enumerable.Repeat(-1, g.Size).ToArray();
        TracedQueue queue = t.Queue("queue", of: "g");

        dist[source] = 0;
        g.SetValue(source, 0);
        g.MarkNode(source, "frontier");
        queue.Push(source);

        while (!queue.IsEmpty)
        {
            int u = queue.Pop();
            g.MarkNode(u, "active");
            foreach (int v in g.Neighbors(u))
            {
                if (dist[v] == -1)
                {
                    dist[v] = dist[u] + 1;
                    g.SetValue(v, dist[v]);
                    g.MarkEdge(u, v, "tree");
                    g.MarkNode(v, "frontier");
                    queue.Push(v);
                }
            }
            g.MarkNode(u, "visited");
        }
        return dist;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Search(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("source").GetInt32());
}
