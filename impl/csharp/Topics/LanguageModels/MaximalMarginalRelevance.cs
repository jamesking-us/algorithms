// Maximal marginal relevance: rerank retrieved candidates so that the picks are relevant to the
// query but not copies of each other. Each pick maximises lambda x relevance minus (1 - lambda) x
// similarity to the most similar candidate already picked.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class MaximalMarginalRelevance
{
    private const string Names = "ABCDEFGHIJKLMNOP";
    private const int Relevance = 0, Repeat = 1, Score = 2, Pick = 3;

    /// <summary>1 for two points in the same place, falling towards 0 as they move apart: 1 / (1 + distance squared).</summary>
    public static double Similarity(TracedPlane plane, int a, int b)
    {
        double dx = plane.X(a) - plane.X(b);
        double dy = plane.Y(a) - plane.Y(b);
        return 1.0 / (1.0 + dx * dx + dy * dy);
    }

    /// <summary>
    /// Pick k candidates one at a time, each the best trade of relevance against repeating an earlier pick.
    /// <paramref name="weight"/> is lambda: 1 ranks by relevance alone, 0 by difference from the earlier picks alone.
    /// Of two candidates with equal scores the earlier is picked.
    /// </summary>
    public static List<int> Rerank(TracedPlane plane, TracedGrid table, int query, List<int> points, double weight, int k)
    {
        var relevance = new List<double>();
        for (int i = 0; i < points.Count; i++)
        {
            plane.Pair(query, points[i]);
            relevance.Add(Similarity(plane, query, points[i]));
            table.SetReal(i, Relevance, relevance[i]);
        }

        var picked = new List<int>();
        bool[] taken = new bool[points.Count];
        while (picked.Count < k && picked.Count < points.Count)
        {
            int best = -1;
            double bestScore = 0.0;
            for (int i = 0; i < points.Count; i++)
            {
                if (taken[i])
                {
                    continue;
                }
                // How much candidate i repeats what is already picked: its similarity to the closest pick.
                double repeat = 0.0;
                int closest = -1;
                foreach (int p in picked)
                {
                    double s = Similarity(plane, points[i], points[p]);
                    if (closest < 0 || s > repeat)
                    {
                        repeat = s;
                        closest = p;
                    }
                }
                if (closest >= 0)
                {
                    plane.Pair(points[i], points[closest]);
                    table.SetReal(i, Repeat, repeat);
                }
                double score = weight * relevance[i] - (1.0 - weight) * repeat;
                table.SetReal(i, Score, score);
                if (best < 0 || score > bestScore)
                {
                    best = i;
                    bestScore = score;
                }
            }
            picked.Add(best);
            taken[best] = true;
            plane.Mark(points[best], "path");
            table.Set(best, Pick, picked.Count);
            table.Mark(best, Pick, "path");
        }
        return picked;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("candidates", input.GetProperty("plane"));
        List<JsonElement> candidates = input.GetProperty("candidates").EnumerateArray().ToList();
        List<string> rows = Enumerable.Range(0, candidates.Count).Select(i => Names[i].ToString()).ToList();
        TracedGrid table = t.Table("scores", rows, ["relevance", "repeats a pick", "score", "pick"]);
        t.Legend("path", "Picked");
        t.Legend("target", "Query");
        var points = new List<int>();
        for (int i = 0; i < candidates.Count; i++)
        {
            points.Add(plane.Add(candidates[i][0].GetDouble(), candidates[i][1].GetDouble(), Names[i].ToString()));
        }
        JsonElement at = input.GetProperty("query");
        int query = plane.Add(at[0].GetDouble(), at[1].GetDouble(), "q", "diamond");
        plane.Mark(query, "target");
        double weight = input.GetProperty("lambda").GetDouble();
        int k = input.GetProperty("k").GetInt32();
        t.Set("lambda", weight);
        t.Set("k", k);
        List<int> picked = Rerank(plane, table, query, points, weight, k);
        t.Set("picks", string.Join(", ", picked.Select(i => Names[i])));
    }
}
