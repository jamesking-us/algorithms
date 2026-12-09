// Strongly connected components (Kosaraju's algorithm): two depth-first passes.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class StronglyConnectedComponents
{
    /// <summary>Return the component number of each node. Components are numbered from 1 as they are found.</summary>
    public static int[] Label(TracedGraph g, Tracer t)
    {
        var incoming = new List<int>[g.Size]; // the graph with every edge reversed
        for (int u = 0; u < g.Size; u++)
        {
            incoming[u] = [];
        }
        foreach (var edge in g.Edges)
        {
            incoming[edge.V].Add(edge.U);
        }
        TracedStack finished = t.Stack("finished", of: "g");

        t.Set("pass", 1);
        bool[] visited = new bool[g.Size];
        for (int start = 0; start < g.Size; start++)
        {
            if (!visited[start])
            {
                Explore(g, t, start, visited, finished);
            }
        }

        t.Set("pass", 2);
        int[] component = new int[g.Size]; // 0 means not assigned yet
        int count = 0;
        while (!finished.IsEmpty)
        {
            int root = finished.Pop();
            if (component[root] == 0)
            {
                count++;
                t.Set("components", count);
                Collect(g, t, root, count, incoming, component);
            }
        }
        return component;
    }

    /// <summary>First pass: ordinary depth-first search that stacks each node at the moment it finishes.</summary>
    private static void Explore(TracedGraph g, Tracer t, int u, bool[] visited, TracedStack finished)
    {
        t.Enter("explore", [("node", g.Label(u))]);
        visited[u] = true;
        g.MarkNode(u, "active");
        foreach (int v in g.Neighbors(u))
        {
            if (!visited[v])
            {
                Explore(g, t, v, visited, finished);
            }
        }
        g.MarkNode(u, "visited");
        finished.Push(u);
        t.Exit();
    }

    /// <summary>Second pass: walk edges backwards from u, gathering every unassigned node that can reach it.</summary>
    private static void Collect(TracedGraph g, Tracer t, int u, int number, List<int>[] incoming, int[] component)
    {
        t.Enter("collect", [("node", g.Label(u))]);
        component[u] = number;
        g.SetValue(u, number);
        g.MarkNode(u, "done");
        foreach (int p in incoming[u])
        {
            g.Inspect(p, u);
            if (component[p] == 0)
            {
                g.MarkEdge(p, u, "tree");
                Collect(g, t, p, number, incoming, component);
            }
            else if (component[p] != number)
            {
                g.MarkEdge(p, u, "rejected"); // p is in an earlier component: this edge runs between two
            }
        }
        t.Exit();
    }

    public static void Run(JsonElement input, Tracer t) => Label(t.Graph("g", input.GetProperty("graph")), t);
}
