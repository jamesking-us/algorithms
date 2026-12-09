// Topological sort (Kahn's algorithm): order the nodes so that every edge points forward.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class TopologicalSort
{
    /// <summary>Return every node in an order that respects the edges, or fewer nodes if there is a cycle.</summary>
    public static int[] Sort(TracedGraph g, Tracer t)
    {
        int[] indegree = new int[g.Size];
        foreach (var edge in g.Edges)
        {
            indegree[edge.V]++;
        }
        TracedQueue ready = t.Queue("ready", of: "g");
        TracedList order = t.List("order", of: "g");

        for (int u = 0; u < g.Size; u++)
        {
            g.SetValue(u, indegree[u]);
            if (indegree[u] == 0)
            {
                g.MarkNode(u, "frontier");
                ready.Push(u);
            }
        }

        while (!ready.IsEmpty)
        {
            int u = ready.Pop();
            g.MarkNode(u, "active");
            order.Append(u);
            foreach (int v in g.Neighbors(u))
            {
                indegree[v]--;
                g.SetValue(v, indegree[v]);
                if (indegree[v] == 0)
                {
                    g.MarkNode(v, "frontier");
                    ready.Push(v);
                }
            }
            g.MarkNode(u, "done");
        }

        if (order.Count < g.Size)
        {
            for (int u = 0; u < g.Size; u++)
            {
                if (indegree[u] > 0)
                {
                    g.MarkNode(u, "rejected");
                }
            }
            t.Note("The nodes that are left wait on each other in a cycle: no order exists");
        }
        return order.ToArray();
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Graph("g", input.GetProperty("graph")), t);
}
