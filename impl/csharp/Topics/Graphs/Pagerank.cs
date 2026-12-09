// PageRank: a page is important if important pages link to it. Repeat the sharing-out until the ranks settle.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class Pagerank
{
    private const double Damping = 0.85; // the share of a page's rank that follows its links; the rest is spread over all pages
    private const double Tolerance = 0.001; // stop when a round changes the ranks by less than this in total
    private const int MaxRounds = 100;

    /// <summary>Return the rank of every page. The ranks are positive and add up to 1.</summary>
    public static double[] Rank(TracedGraph g, Tracer t)
    {
        int n = g.Size;
        var links = new List<int>[n]; // the pages each page links to
        for (int u = 0; u < n; u++)
        {
            links[u] = [];
        }
        foreach (var (u, v, _) in g.Edges)
        {
            links[u].Add(v);
        }
        for (int u = 0; u < n; u++)
        {
            if (links[u].Count == 0)
            {
                t.Note($"{g.Label(u)} links to nothing. Its rank is shared among all pages, as if it linked to every one");
            }
        }

        double[] rank = new double[n];
        for (int u = 0; u < n; u++)
        {
            rank[u] = 1.0 / n;
            g.SetValue(u, rank[u]);
        }
        TracedPlot chart = t.Plot("change", ["total change"], "round", "total change");
        t.Set("tolerance", Tolerance);
        int rounds = 0;
        double change = 1.0;
        while (change >= Tolerance && rounds < MaxRounds)
        {
            rounds++;
            t.Set("round", rounds);
            double stranded = 0.0; // rank held by pages with no links
            for (int u = 0; u < n; u++)
            {
                if (links[u].Count == 0)
                {
                    stranded += rank[u];
                }
            }
            // Every page starts the round with the same small amount, whoever links to it.
            double share = (1.0 - Damping) / n + Damping * stranded / n;
            double[] newRank = new double[n];
            Array.Fill(newRank, share);
            for (int u = 0; u < n; u++)
            {
                if (links[u].Count > 0)
                {
                    double gift = Damping * rank[u] / links[u].Count;
                    foreach (int v in links[u])
                    {
                        if (rounds == 1)
                        {
                            g.Inspect(u, v);
                        }
                        newRank[v] += gift;
                    }
                }
            }

            change = 0.0;
            for (int u = 0; u < n; u++)
            {
                change += Math.Abs(newRank[u] - rank[u]);
                rank[u] = newRank[u];
                g.SetValue(u, rank[u]);
            }
            chart.Add("total change", rounds, change);
        }

        if (change < Tolerance)
        {
            t.Note($"The last round moved less than the tolerance in total: the ranks have settled after {rounds} rounds");
        }
        return rank;
    }

    public static void Run(JsonElement input, Tracer t) => Rank(t.Graph("g", input.GetProperty("graph")), t);
}
