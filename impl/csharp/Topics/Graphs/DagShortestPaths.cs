// Shortest paths in a DAG: put the nodes in topological order, then relax every edge once, in that order.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class DagShortestPaths
{
    /// <summary>Kahn's algorithm: return the nodes in an order where every edge points forward.</summary>
    private static int[] TopologicalOrder(TracedGraph g, Tracer t)
    {
        int[] indegree = new int[g.Size];
        foreach (var (_, v, _) in g.Edges)
        {
            indegree[v] += 1;
        }
        TracedQueue ready = t.Queue("ready", of: "g");
        TracedList order = t.List("order", of: "g");
        for (int u = 0; u < g.Size; u++)
        {
            if (indegree[u] == 0)
            {
                ready.Push(u);
            }
        }
        while (!ready.IsEmpty)
        {
            int u = ready.Pop();
            order.Append(u);
            g.MarkNode(u, "visited");
            foreach (int v in g.Neighbors(u))
            {
                indegree[v] -= 1;
                if (indegree[v] == 0)
                {
                    ready.Push(v);
                }
            }
        }
        return order.ToArray();
    }

    /// <summary>
    /// Return the cost of the cheapest route from source to each node (infinity if none).
    /// With <c>longest</c>, return the cost of the dearest route instead (minus infinity if none).
    /// Edge weights may be negative; the graph must have no cycle.
    /// </summary>
    public static double[] ShortestPaths(TracedGraph g, Tracer t, int source, bool longest)
    {
        int[] order = TopologicalOrder(g, t);
        if (longest)
        {
            t.Note("Every edge points forward in this order. One pass keeps the larger candidate at each node: the longest routes");
        }
        else
        {
            t.Note("Every edge points forward in this order, so one pass relaxes each edge after its tail is final");
        }
        double unreached = longest ? double.NegativeInfinity : double.PositiveInfinity;
        double[] dist = Enumerable.Repeat(unreached, g.Size).ToArray();
        int[] parent = Enumerable.Repeat(-1, g.Size).ToArray();
        dist[source] = 0;
        g.SetValue(source, 0);

        foreach (int u in order)
        {
            if (dist[u] == unreached)
            {
                g.MarkNode(u, "rejected"); // no route from the source reaches u
                continue;
            }
            g.MarkNode(u, "active");
            foreach (int v in g.Neighbors(u))
            {
                double candidate = dist[u] + g.Weight(u, v);
                bool better = longest ? candidate > dist[v] : candidate < dist[v];
                if (better)
                {
                    if (parent[v] != -1)
                    {
                        g.MarkEdge(parent[v], v, "idle");
                    }
                    dist[v] = candidate;
                    parent[v] = u;
                    g.SetValue(v, candidate);
                    g.MarkEdge(u, v, "tree");
                }
            }
            g.MarkNode(u, "done");
        }
        return dist;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        ShortestPaths(g, t, input.GetProperty("source").GetInt32(), input.GetProperty("longest").GetBoolean());
    }
}
