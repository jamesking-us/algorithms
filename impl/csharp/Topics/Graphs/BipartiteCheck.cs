// Bipartite check: try to split the nodes into two sides so that every edge crosses between them.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class BipartiteCheck
{
    /// <summary>
    /// Two-colour an undirected graph breadth-first, one connected component at a time.
    /// If the graph is bipartite, Side[u] is 0 or 1 and Cycle is empty. Otherwise Cycle lists the
    /// nodes of a cycle of odd length, which proves that no split exists.
    /// </summary>
    public static (int[] Side, List<int> Cycle) Check(TracedGraph g, Tracer t)
    {
        int[] side = Enumerable.Repeat(-1, g.Size).ToArray();
        int[] parent = Enumerable.Repeat(-1, g.Size).ToArray();
        TracedQueue queue = t.Queue("queue", of: "g");

        for (int start = 0; start < g.Size; start++)
        {
            if (side[start] != -1)
            {
                continue; // already coloured as part of an earlier component
            }
            side[start] = 0;
            g.SetValue(start, 0);
            g.MarkNode(start, "frontier");
            queue.Push(start);
            while (!queue.IsEmpty)
            {
                int u = queue.Pop();
                g.MarkNode(u, "active");
                foreach (int v in g.Neighbors(u))
                {
                    if (side[v] == -1)
                    {
                        side[v] = 1 - side[u]; // a neighbour must go on the other side
                        parent[v] = u;
                        g.SetValue(v, side[v]);
                        g.MarkEdge(u, v, "tree");
                        g.MarkNode(v, "frontier");
                        queue.Push(v);
                    }
                    else if (side[v] == side[u])
                    {
                        List<int> cycle = OddCycle(g, parent, u, v);
                        t.Note($"{g.Label(u)} and {g.Label(v)} are joined but on the same side: not bipartite");
                        return (side, cycle);
                    }
                }
                g.MarkNode(u, "visited");
            }
        }

        t.Note("Every edge joins side 0 to side 1: the graph is bipartite");
        return (side, []);
    }

    /// <summary>Two nodes on the same side are at the same depth: climb from both until the climbs meet.</summary>
    private static List<int> OddCycle(TracedGraph g, int[] parent, int u, int v)
    {
        var upFromU = new List<int> { u };
        var upFromV = new List<int> { v };
        g.MarkEdge(u, v, "path");
        while (u != v)
        {
            g.MarkEdge(u, parent[u], "path");
            g.MarkEdge(v, parent[v], "path");
            u = parent[u];
            v = parent[v];
            upFromU.Add(u);
            upFromV.Add(v);
        }
        upFromV.RemoveAt(upFromV.Count - 1); // the meeting point is already at the end of the other climb
        upFromV.Reverse();
        upFromU.AddRange(upFromV);
        return upFromU;
    }

    public static void Run(JsonElement input, Tracer t) => Check(t.Graph("g", input.GetProperty("graph")), t);
}
