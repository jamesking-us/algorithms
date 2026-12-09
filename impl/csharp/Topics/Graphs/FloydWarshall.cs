// Floyd-Warshall: shortest distances between every pair of nodes, allowing one more stopover at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class FloydWarshall
{
    /// <summary>Return the length of a shortest route from each node to each node (null if there is none).</summary>
    public static int?[,] AllPairs(TracedGraph g, Tracer t)
    {
        int n = g.Size;
        var labels = new List<string>();
        for (int u = 0; u < n; u++)
        {
            labels.Add(g.Label(u));
        }
        TracedGrid dist = t.Table("dist", labels, labels); // row: from, column: to
        bool[,] known = new bool[n, n]; // known[i, j]: some route from i to j has been found

        for (int u = 0; u < n; u++)
        {
            for (int v = 0; v < n; v++)
            {
                if (u == v)
                {
                    known[u, u] = true;
                    dist.Set(u, u, 0);
                }
                else
                {
                    dist.SetText(u, v, "∞"); // no route known yet
                }
            }
        }
        foreach (var (u, v, weight) in g.Edges)
        {
            Shorten(dist, known, u, v, (int)weight);
            if (!g.Directed)
            {
                Shorten(dist, known, v, u, (int)weight);
            }
        }

        for (int k = 0; k < n; k++)
        {
            g.MarkNode(k, "active"); // from now on routes may also pass through k
            for (int i = 0; i < n; i++)
            {
                if (i == k || !known[i, k])
                {
                    continue; // no route from i to k, so none from i through k
                }
                int toK = dist.Get(i, k);
                for (int j = 0; j < n; j++)
                {
                    if (j == k || !known[k, j])
                    {
                        continue;
                    }
                    int fromK = dist.Get(k, j);
                    Shorten(dist, known, i, j, toK + fromK);
                }
            }
            g.MarkNode(k, "visited");
        }

        var result = new int?[n, n];
        for (int i = 0; i < n; i++)
        {
            for (int j = 0; j < n; j++)
            {
                result[i, j] = known[i, j] ? dist.Value(i, j) : null;
            }
        }
        return result;
    }

    /// <summary>Record a route from i to j of this length if it beats the best one known.</summary>
    private static void Shorten(TracedGrid dist, bool[,] known, int i, int j, int length)
    {
        if (!known[i, j] || length < dist.Value(i, j))
        {
            known[i, j] = true;
            dist.Set(i, j, length);
        }
    }

    public static void Run(JsonElement input, Tracer t) => AllPairs(t.Graph("g", input.GetProperty("graph")), t);
}
