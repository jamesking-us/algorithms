// Tree diameter: the longest path in a tree, found with two searches. The node farthest from anywhere is one end of it.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class TreeDiameter
{
    /// <summary>
    /// Breadth-first search of the tree from start, adding up edge weights along the way.
    /// Returns the farthest node (the first in node order if several tie), every node's distance and
    /// every node's parent on its path from start. In a tree each node has exactly one such path, so
    /// the first distance found for a node is its only one.
    /// </summary>
    private static (int Far, int[] Distance, int[] Parent) Farthest(TracedGraph g, TracedQueue queue, int start)
    {
        int n = g.Size;
        int[] distance = Enumerable.Repeat(-1, n).ToArray();
        int[] parent = Enumerable.Repeat(-1, n).ToArray();
        distance[start] = 0;
        g.SetValue(start, 0);
        g.MarkNode(start, "pivot");
        queue.Push(start);
        while (!queue.IsEmpty)
        {
            int u = queue.Pop();
            if (u != start)
            {
                g.MarkNode(u, "visited");
            }
            foreach (int v in g.Neighbors(u))
            {
                if (distance[v] == -1)
                {
                    distance[v] = distance[u] + (int)g.Weight(u, v);
                    parent[v] = u;
                    g.SetValue(v, distance[v]);
                    g.MarkEdge(u, v, "tree");
                    g.MarkNode(v, "frontier");
                    queue.Push(v);
                }
            }
        }
        int far = start;
        for (int v = 0; v < n; v++)
        {
            if (distance[v] > distance[far])
            {
                far = v;
            }
        }
        g.MarkNode(far, "target");
        return (far, distance, parent);
    }

    /// <summary>Return the length of the longest path in the tree and the path itself, as a list of nodes.</summary>
    public static (int Length, List<int> Path) Diameter(TracedGraph g, Tracer t, int start)
    {
        TracedQueue queue = t.Queue("queue", of: "g");
        var (end, _, firstParent) = Farthest(g, queue, start);
        t.Note($"{g.Label(end)} is farthest from {g.Label(start)}, so it is one end of a longest path. Search again from {g.Label(end)}");
        for (int v = 0; v < g.Size; v++)
        {
            g.SetValue(v, null);
            if (v != end)
            {
                g.MarkNode(v, "idle");
            }
            if (firstParent[v] != -1)
            {
                g.MarkEdge(firstParent[v], v, "idle");
            }
        }

        var (other, distance, parent) = Farthest(g, queue, end);
        var path = new List<int> { other };
        g.MarkNode(other, "path");
        while (path[^1] != end)
        {
            int v = path[^1];
            g.MarkEdge(parent[v], v, "path");
            g.MarkNode(parent[v], "path");
            path.Add(parent[v]);
        }
        t.Set("diameter", distance[other]);
        return (distance[other], path);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Start");
        t.Legend("target", "Farthest");
        Diameter(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("start").GetInt32());
    }
}
