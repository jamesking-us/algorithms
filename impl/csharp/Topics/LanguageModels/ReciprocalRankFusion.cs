// Reciprocal rank fusion: merge a keyword ranking and a semantic ranking of the same documents.
// Every list that returned a document gives it 1 / (k + its rank there); the sums decide the final order.
// Only ranks are used, so the two searches' scores need not be on the same scale.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class ReciprocalRankFusion
{
    private static readonly string[] Sources = ["keyword", "semantic"];
    private static readonly int[] Score = [0, 2]; // the column of each search's own score
    private static readonly int[] Rank = [1, 3]; // the column of the document's rank in each search
    private const int Fused = 4, Final = 5;
    private const double Shown = 1000.0; // the table shows fused scores times 1000: a cell has room for three digits

    /// <summary>The documents with a positive score, best first. Equal scores keep their original order.</summary>
    public static List<int> Ranking(IReadOnlyList<double> scores)
    {
        var order = new List<int>();
        for (int d = 0; d < scores.Count; d++)
        {
            if (scores[d] > 0.0)
            {
                int place = order.Count;
                while (place > 0 && scores[d] > scores[order[place - 1]])
                {
                    place--;
                }
                order.Insert(place, d);
            }
        }
        return order;
    }

    /// <summary>Each document's fused score: the sum of 1 / (k + rank) over the lists it appears in.</summary>
    public static double[] Fuse(TracedGrid table, List<List<int>> rankings, double k, int documents)
    {
        double[] fused = new double[documents];
        for (int source = 0; source < rankings.Count; source++)
        {
            for (int position = 0; position < rankings[source].Count; position++)
            {
                int d = rankings[source][position];
                int rank = position + 1;
                table.Set(d, Rank[source], rank);
                fused[d] += 1.0 / (k + rank);
                table.SetReal(d, Fused, Shown * fused[d]);
            }
        }
        return fused;
    }

    private static string PlaceName(int rank) => rank == 0 ? "not returned" : $"rank {rank}";

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> names = input.GetProperty("documents").EnumerateArray().Select(name => name.GetString()!).ToList();
        int k = input.GetProperty("k").GetInt32();
        TracedGrid table = t.Table("fusion", names,
            ["keyword score", "keyword rank", "semantic score", "semantic rank", "fused x 1000", "final rank"]);
        t.Legend("path", "Winner");
        t.Set("k", k);

        // What each search reports. A score of 0 means that search did not return the document.
        List<List<double>> scores = Sources
            .Select(source => input.GetProperty(source).EnumerateArray().Select(x => x.GetDouble()).ToList())
            .ToList();
        for (int source = 0; source < Sources.Length; source++)
        {
            for (int d = 0; d < names.Count; d++)
            {
                if (scores[source][d] > 0.0)
                {
                    table.SetReal(d, Score[source], scores[source][d]);
                }
                else
                {
                    table.SetText(d, Score[source], "-");
                }
            }
        }

        List<List<int>> rankings = scores.Select(Ranking).ToList();
        double[] fused = Fuse(table, rankings, k, names.Count);
        List<int> final = Ranking(fused);
        for (int position = 0; position < final.Count; position++)
        {
            table.Set(final[position], Final, position + 1);
        }
        if (final.Count > 0)
        {
            int winner = final[0];
            table.Mark(winner, Fused, "path");
            table.Mark(winner, Final, "path");
            t.Note($"{names[winner]} wins: keyword {PlaceName(table.Value(winner, Rank[0]))}, semantic {PlaceName(table.Value(winner, Rank[1]))}");
        }
    }
}
