// k-core decomposition: peel away every node with fewer than k neighbours left, for k = 1, 2, 3, ...; what survives is the k-core.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class KCoreDecomposition
{
    /// <summary>
    /// Return the core number of every node: the largest k for which it belongs to the k-core.
    /// The k-core is what is left of an undirected graph after nodes with fewer than k neighbours
    /// are removed, again and again, until none is left.
    /// </summary>
    public static int[] CoreNumbers(TracedGraph g, TracedGrid cores, Tracer t)
    {
        int n = g.Size;
        int[] degree = new int[n];
        foreach (var (u, v, _) in g.Edges)
        {
            degree[u] += 1;
            degree[v] += 1;
        }
        for (int u = 0; u < n; u++)
        {
            g.SetValue(u, degree[u]);
        }
        bool[] removed = new bool[n];
        int[] core = new int[n];
        TracedQueue peel = t.Queue("peel", of: "g");
        int remaining = n;
        int k = 0;
        while (remaining > 0)
        {
            k += 1;
            t.Set("k", k);
            bool[] queued = new bool[n];
            for (int u = 0; u < n; u++)
            {
                if (!removed[u] && degree[u] < k)
                {
                    queued[u] = true;
                    g.MarkNode(u, "frontier");
                    peel.Push(u);
                }
            }
            while (!peel.IsEmpty)
            {
                int u = peel.Pop();
                removed[u] = true;
                remaining -= 1;
                core[u] = k - 1; // u survived into the (k-1)-core but not into the k-core
                cores.Set(0, u, core[u]);
                g.SetValue(u, null);
                g.MarkNode(u, "visited");
                foreach (int v in g.Neighbors(u))
                {
                    if (!removed[v])
                    {
                        g.MarkEdge(u, v, "rejected");
                        degree[v] -= 1;
                        g.SetValue(v, degree[v]);
                        if (degree[v] < k && !queued[v])
                        {
                            queued[v] = true;
                            g.MarkNode(v, "frontier");
                            peel.Push(v);
                        }
                    }
                }
            }
        }

        int innermost = 0;
        for (int u = 0; u < n; u++)
        {
            innermost = Math.Max(innermost, core[u]);
        }
        t.Note($"The innermost core is the {innermost}-core: every node in it has at least {innermost} neighbours in it");
        for (int u = 0; u < n; u++)
        {
            if (core[u] == innermost)
            {
                g.MarkNode(u, "target");
            }
        }
        foreach (var (u, v, _) in g.Edges)
        {
            if (core[u] == innermost && core[v] == innermost)
            {
                g.MarkEdge(u, v, "target");
            }
        }
        return core;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "To peel");
        t.Legend("visited", "Peeled");
        t.Legend("rejected", "Removed");
        t.Legend("target", "Innermost core");
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        TracedGrid cores = t.Table("cores", ["core"], Enumerable.Range(0, g.Size).Select(g.Label).ToList());
        CoreNumbers(g, cores, t);
    }
}
