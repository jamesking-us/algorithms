// Kruskal's algorithm: build a minimum spanning tree from the cheapest edges that close no cycle.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class Kruskal
{
    /// <summary>Return the edges of a minimum spanning forest, in the order they were chosen.</summary>
    public static List<(int U, int V, double Weight)> SpanningForest(TracedGraph g, Tracer t)
    {
        var edges = g.Edges;
        int[] byWeight = Enumerable.Range(0, edges.Count)
            .OrderBy(k => edges[k].Weight).ThenBy(k => k) // ties keep input order
            .ToArray();
        int[] leader = Enumerable.Range(0, g.Size).ToArray(); // union-find: follow leader[] upwards to reach a tree's root
        int[] size = Enumerable.Repeat(1, g.Size).ToArray();
        var chosen = new List<(int U, int V, double Weight)>();
        double total = 0;

        foreach (int k in byWeight)
        {
            var (u, v, weight) = edges[k];
            g.Inspect(u, v);
            int rootU = Find(leader, u);
            int rootV = Find(leader, v);
            if (rootU == rootV)
            {
                g.MarkEdge(u, v, "rejected"); // u and v are already joined: this edge would close a cycle
                continue;
            }
            Union(leader, size, rootU, rootV);
            chosen.Add(edges[k]);
            g.MarkEdge(u, v, "tree");
            total += weight;
            t.Set("total weight", total);
        }
        return chosen;
    }

    /// <summary>Return the root of x's tree, pointing everything on the way straight at it.</summary>
    private static int Find(int[] leader, int x)
    {
        if (leader[x] != x)
        {
            leader[x] = Find(leader, leader[x]);
        }
        return leader[x];
    }

    /// <summary>Join the trees rooted at a and b, hanging the smaller under the larger.</summary>
    private static void Union(int[] leader, int[] size, int a, int b)
    {
        if (size[a] < size[b])
        {
            (a, b) = (b, a);
        }
        leader[b] = a;
        size[a] += size[b];
    }

    public static void Run(JsonElement input, Tracer t) => SpanningForest(t.Graph("g", input.GetProperty("graph")), t);
}
