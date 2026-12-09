// Depth-first search: follow one route as far as it goes, then back up and try the next.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class DepthFirstSearch
{
    /// <summary>Return the nodes that can be reached from source, in the order they were discovered.</summary>
    public static int[] Search(TracedGraph g, Tracer t, int source)
    {
        bool[] visited = new bool[g.Size];
        TracedList order = t.List("order", of: "g");
        Visit(g, t, source, visited, order);
        return order.ToArray();
    }

    private static void Visit(TracedGraph g, Tracer t, int u, bool[] visited, TracedList order)
    {
        t.Enter("visit", [("node", g.Label(u))]);
        visited[u] = true;
        order.Append(u);
        g.SetValue(u, order.Count);
        g.MarkNode(u, "active");
        foreach (int v in g.Neighbors(u))
        {
            if (!visited[v])
            {
                g.MarkEdge(u, v, "tree");
                Visit(g, t, v, visited, order);
            }
        }
        g.MarkNode(u, "visited");
        t.Exit();
    }

    public static void Run(JsonElement input, Tracer t) =>
        Search(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("source").GetInt32());
}
