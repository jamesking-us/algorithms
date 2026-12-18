// Rotary position encoding: a query at position m and a key at position n are each turned by an
// angle proportional to their position before their dot product is taken. The product then depends
// only on the distance n - m: move both by the same amount and the score does not change. Adding a
// position vector instead, the older way, gives a score that changes when both are moved.
//
// Only the position arithmetic is shown: the query and key vectors are given, no model computes them.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class RotaryPositionEncoding
{
    private const int QueryAt = 0, KeyAt = 1, Distance = 2; // the first columns of the scores table; the score is in the last

    /// <summary>One two-dimensional slice of the query and the key, and the angle one position turns it by.</summary>
    public sealed record Pair(double[] Query, double[] Key, double Theta);

    /// <summary>The value to three decimal places, so that scores that differ only in the last bits read the same.</summary>
    public static double Rounded(double value) => Math.Floor(value * 1000.0 + 0.5) / 1000.0;

    /// <summary>The vector turned anticlockwise by the angle.</summary>
    public static double[] Rotate(double[] v, double angle)
    {
        double c = Fmath.Cos(angle);
        double s = Fmath.Sin(angle);
        return [v[0] * c - v[1] * s, v[0] * s + v[1] * c];
    }

    /// <summary>Rotary encoding: turn the vector by position * theta.</summary>
    public static double[] Rotary(double[] v, int position, double theta) => Rotate(v, position * theta);

    /// <summary>Absolute encoding: add the position's own vector, (cos, sin) of position * theta.</summary>
    public static double[] Additive(double[] v, int position, double theta)
    {
        double x = v[0] + Fmath.Cos(position * theta);
        double y = v[1] + Fmath.Sin(position * theta);
        return [x, y];
    }

    public static double[] Encode(double[] v, int position, double theta, string mode) =>
        mode == "rotary" ? Rotary(v, position, theta) : Additive(v, position, theta);

    /// <summary>
    /// The attention score of a query at position m with a key at position n: the dot products of
    /// the encoded pairs, added up.
    /// </summary>
    public static double Score(List<Pair> pairs, int m, int n, string mode)
    {
        double total = 0.0;
        foreach (Pair pair in pairs)
        {
            double[] q = Encode(pair.Query, m, pair.Theta, mode);
            double[] k = Encode(pair.Key, n, pair.Theta, mode);
            total += q[0] * k[0] + q[1] * k[1];
        }
        return total;
    }

    /// <summary>Score every case, showing each pair's query and key where the encoding puts them.</summary>
    public static List<double> Compare(List<Pair> pairs, List<int[]> cases, string mode,
        List<TracedPlane> planes, TracedGrid table, TracedPlot chart)
    {
        var dots = new List<int[]>();
        for (int p = 0; p < pairs.Count; p++)
        {
            int q = planes[p].Add(pairs[p].Query[0], pairs[p].Query[1], "q", "diamond");
            int k = planes[p].Add(pairs[p].Key[0], pairs[p].Key[1], "k");
            dots.Add([q, k]);
        }
        int last = table.Cols - 1; // the column of the score
        var scores = new List<double>();
        for (int i = 0; i < cases.Count; i++)
        {
            int m = cases[i][0];
            int n = cases[i][1];
            int row = table.AddRow((i + 1).ToString());
            table.Set(row, QueryAt, m);
            table.Set(row, KeyAt, n);
            table.Set(row, Distance, n - m);
            for (int p = 0; p < pairs.Count; p++)
            {
                double[] q = Encode(pairs[p].Query, m, pairs[p].Theta, mode);
                double[] k = Encode(pairs[p].Key, n, pairs[p].Theta, mode);
                planes[p].Move(dots[p][0], q[0], q[1]);
                planes[p].Path("query", [(0.0, 0.0), (q[0], q[1])], state: "pivot");
                planes[p].Move(dots[p][1], k[0], k[1]);
                planes[p].Path("key", [(0.0, 0.0), (k[0], k[1])], state: "tree");
                planes[p].Pair(dots[p][0], dots[p][1]);
                if (pairs.Count > 1)
                {
                    table.SetReal(row, Distance + 1 + p, Rounded(q[0] * k[0] + q[1] * k[1]));
                }
            }
            double value = Rounded(Score(pairs, m, n, mode));
            scores.Add(value);
            table.SetReal(row, last, value);
            // Does this case score the same as an earlier one with the same distance between the positions?
            for (int j = 0; j < i; j++)
            {
                if (cases[j][1] - cases[j][0] == n - m)
                {
                    table.Mark(row, last, scores[j] == value ? "done" : "rejected");
                    break;
                }
            }
            chart.Add("score", i + 1, value);
        }
        return scores;
    }

    private static double[] Vector(JsonElement item) => item.EnumerateArray().Select(x => x.GetDouble()).ToArray();

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Query");
        t.Legend("tree", "Key");
        t.Legend("done", "Same distance, same score");
        t.Legend("rejected", "Same distance, different score");
        List<Pair> pairs = input.GetProperty("pairs").EnumerateArray()
            .Select(pair => new Pair(Vector(pair.GetProperty("query")), Vector(pair.GetProperty("key")),
                pair.GetProperty("theta").GetDouble())).ToList();
        string mode = input.GetProperty("mode").GetString()!;
        List<int[]> cases = input.GetProperty("cases").EnumerateArray()
            .Select(item => new[] { item[0].GetInt32(), item[1].GetInt32() }).ToList();
        var planes = new List<TracedPlane>();
        var columns = new List<string> { "query at", "key at", "distance" };
        for (int p = 0; p < pairs.Count; p++)
        {
            planes.Add(t.Plane(pairs.Count > 1 ? $"pair {p + 1}" : "vectors", input.GetProperty("plane")));
            if (pairs.Count > 1)
            {
                columns.Add($"pair {p + 1}");
            }
        }
        columns.Add("score");
        TracedGrid table = t.Table("scores", new List<string>(), columns);
        TracedPlot chart = t.Plot("score of each case", ["score"], "case", "score");
        t.Set("encoding", mode);
        Compare(pairs, cases, mode, planes, table, chart);
    }
}
