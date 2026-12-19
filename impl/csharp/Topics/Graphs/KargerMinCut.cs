// Karger's randomised minimum cut: contract random edges until two groups of nodes remain, and keep the
// lightest cut found over many independent runs.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class KargerMinCut
{
    /// <summary>The total weight of the edges with one end on each side.</summary>
    public static int CutWeight(IReadOnlyList<(int U, int V, double Weight)> edges, bool[] side)
    {
        int total = 0;
        foreach (var (u, v, w) in edges)
        {
            if (side[u] != side[v])
            {
                total += (int)w;
            }
        }
        return total;
    }

    /// <summary>The lightest cut, by trying every way to split the nodes in two (node 0 stays on the first side).</summary>
    public static int TrueMinimum(TracedGraph g)
    {
        int n = g.Size;
        int best = -1;
        for (int mask = 1; mask < 1 << (n - 1); mask++)
        {
            bool[] side = new bool[n];
            for (int u = 1; u < n; u++)
            {
                side[u] = ((mask >> (u - 1)) & 1) == 1;
            }
            int weight = CutWeight(g.Edges, side);
            if (best == -1 || weight < best)
            {
                best = weight;
            }
        }
        return best;
    }

    /// <summary>
    /// One run: while more than two groups remain, pick an edge between two groups at random, with probability
    /// in proportion to its weight, and merge its groups. Returns the group of each node at the end.
    /// </summary>
    public static int[] Contract(TracedGraph g, Prng prng, Tracer t)
    {
        var edges = g.Edges.ToList();
        int n = g.Size;
        int[] group = Enumerable.Range(0, n).ToArray(); // every node starts as a group of its own
        bool[] inside = new bool[edges.Count]; // whether the edge now joins two nodes of one group
        int groups = n;
        while (groups > 2)
        {
            int total = 0;
            foreach (var (u, v, w) in edges)
            {
                if (group[u] != group[v])
                {
                    total += (int)w;
                }
            }
            if (total == 0)
            {
                break; // the graph is not connected: the groups left are already cut apart by nothing
            }
            int pick = prng.NextInt(total); // a point along the crossing edges laid end to end
            int chosen = -1;
            for (int k = 0; k < edges.Count; k++)
            {
                var (u, v, w) = edges[k];
                if (group[u] != group[v])
                {
                    if (pick < (int)w)
                    {
                        chosen = k;
                        break;
                    }
                    pick -= (int)w;
                }
            }
            var (a, b, _) = edges[chosen];
            int keep = group[a], gone = group[b];
            g.MarkEdge(a, b, "tree");
            inside[chosen] = true;
            for (int x = 0; x < n; x++)
            {
                if (group[x] == gone)
                {
                    group[x] = keep;
                }
            }
            groups--;
            t.Set("groups", groups);
            for (int k = 0; k < edges.Count; k++)
            {
                if (!inside[k] && group[edges[k].U] == group[edges[k].V])
                {
                    inside[k] = true;
                    g.MarkEdge(edges[k].U, edges[k].V, "rejected"); // a loop on the merged group: it can never be cut
                }
            }
        }
        return group;
    }

    /// <summary>Colour the two groups and the edges between them.</summary>
    private static void ShowCut(TracedGraph g, int[] group)
    {
        for (int u = 0; u < g.Size; u++)
        {
            g.MarkNode(u, group[u] == group[0] ? "active" : "done");
        }
        foreach (var (u, v, _) in g.Edges)
        {
            if (group[u] != group[v])
            {
                g.MarkEdge(u, v, "target");
            }
        }
    }

    private static void Clear(TracedGraph g)
    {
        for (int u = 0; u < g.Size; u++)
        {
            g.MarkNode(u, "idle");
        }
        foreach (var (u, v, _) in g.Edges)
        {
            g.MarkEdge(u, v, "idle");
        }
    }

    /// <summary>Return the lightest cut found in `runs` runs. The first `shown` runs are traced step by step.</summary>
    public static int Karger(TracedGraph g, int runs, int shown, Prng prng, Tracer t)
    {
        int n = g.Size;
        int minimum = TrueMinimum(g);
        TracedPlot chart = t.Plot("cuts", ["cut found", "best so far"], "run", "cut weight", steps: ["best so far"]);
        chart.Reference("minimum cut", minimum);
        int best = -1;
        int[] bestGroup = [];
        int hits = 0;
        for (int run = 1; run <= runs; run++)
        {
            bool quiet = run > shown;
            if (run == shown + 1)
            {
                t.Note($"Skipping ahead: the other {runs - shown} runs are shown only on the chart");
            }
            if (quiet)
            {
                t.Pause();
            }
            t.Set("run", run);
            if (run > 1)
            {
                Clear(g);
            }
            int[] group = Contract(g, prng, t);
            bool[] side = group.Select(x => x == group[0]).ToArray();
            int cut = CutWeight(g.Edges, side);
            ShowCut(g, group);
            t.Resume();
            if (!quiet)
            {
                t.Note($"Run {run}: two groups remain, and the edges between them weigh {cut}");
            }
            if (cut == minimum)
            {
                hits++;
            }
            if (best == -1 || cut < best)
            {
                best = cut;
                bestGroup = group;
            }
            chart.Add("cut found", run, cut);
            chart.Add("best so far", run, best);
        }
        if (runs > shown)
        {
            Clear(g);
            ShowCut(g, bestGroup);
        }
        t.Set("best cut", best);
        t.Set("runs that found the minimum", hits);
        int pairs = n * (n - 1) / 2;
        t.Note($"{hits} of {runs} runs found a cut of weight {minimum}, the minimum. For {n} nodes the theory promises " +
               $"at least 1 run in {pairs}: {pairs} runs all miss with probability below 1/e, and {pairs} times ln n runs " +
               "below 1/n");
        return best;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("tree", "Contracted");
        t.Legend("rejected", "Inside a group");
        t.Legend("target", "Cut edge");
        t.Legend("active", "Side of the first node");
        t.Legend("done", "Other side");
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        Karger(g, input.GetProperty("runs").GetInt32(), input.GetProperty("shown").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()), t);
    }
}
