// Embedding similarity search: rank texts by the cosine of the angle between each text's embedding
// vector and the query's, and keep the k best. The vectors are given; a real system gets them from a model.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class EmbeddingSearch
{
    private const string Names = "ABCDEFGHIJKLMNOP";
    private const int Dot = 0, Length2 = 1, CosineColumn = 2, Rank = 3;
    private static readonly (double X, double Y) Origin = (0.0, 0.0);

    /// <summary>Newton's method with a fixed number of steps, so that every language gets the same digits.</summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double root = x > 1.0 ? x : 1.0;
        for (int step = 0; step < 40; step++)
        {
            root = 0.5 * (root + x / root);
        }
        return root;
    }

    /// <summary>The cosine of the angle between two vectors, from their dot product and squared lengths.</summary>
    public static double Cosine(double dot, double length2, double queryLength2)
    {
        if (length2 * queryLength2 <= 0.0)
        {
            return 0.0; // a vector of length zero points nowhere: call it unrelated
        }
        return dot / SquareRoot(length2 * queryLength2);
    }

    /// <summary>
    /// Is vector a at a smaller angle to the query than vector b?
    /// The query's length is the same on both sides, so this compares dot·|dot| / length², which is
    /// the cosine squared with its sign kept. Cross-multiplying leaves no division and no square root.
    /// </summary>
    public static bool MoreSimilar(double dotA, double length2A, double dotB, double length2B) =>
        dotA * Math.Abs(dotA) * length2B > dotB * Math.Abs(dotB) * length2A;

    /// <summary>The k vectors most similar to the query, most similar first. Of two equally similar, the earlier comes first.</summary>
    public static List<int> TopK(TracedPlane plane, TracedGrid table, int query, List<int> points, int k)
    {
        double qx = plane.X(query);
        double qy = plane.Y(query);
        double queryLength2 = qx * qx + qy * qy;
        var dots = new List<double>();
        var lengths = new List<double>();
        var best = new List<int>();
        for (int i = 0; i < points.Count; i++)
        {
            plane.Pair(query, points[i]);
            double x = plane.X(points[i]);
            double y = plane.Y(points[i]);
            double dot = qx * x + qy * y;
            double length2 = x * x + y * y;
            table.SetReal(i, Dot, dot);
            table.SetReal(i, Length2, length2);
            table.SetReal(i, CosineColumn, Cosine(dot, length2, queryLength2));
            dots.Add(dot);
            lengths.Add(length2 > 0.0 ? length2 : 1.0);
            // Find where this vector belongs among the best found so far.
            int place = best.Count;
            while (place > 0 && MoreSimilar(dot, lengths[i], dots[best[place - 1]], lengths[best[place - 1]]))
            {
                place--;
            }
            if (place < k)
            {
                best.Insert(place, i);
                plane.Mark(points[i], "frontier");
                if (best.Count > k)
                {
                    plane.Mark(points[best[k]], "idle");
                    best.RemoveAt(k);
                }
            }
        }
        return best;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("embeddings", input.GetProperty("plane"));
        List<JsonElement> texts = input.GetProperty("texts").EnumerateArray().ToList();
        var rows = new List<string>();
        for (int i = 0; i < texts.Count; i++)
        {
            rows.Add($"{Names[i]}: {texts[i].GetProperty("text").GetString()}");
        }
        TracedGrid table = t.Table("similarity", rows, ["dot product", "length squared", "cosine", "rank"]);
        t.Legend("frontier", "Among the k best so far");
        t.Legend("path", "In the top k");
        t.Legend("target", "Query");
        var points = new List<int>();
        for (int i = 0; i < texts.Count; i++)
        {
            double x = texts[i].GetProperty("vector")[0].GetDouble();
            double y = texts[i].GetProperty("vector")[1].GetDouble();
            points.Add(plane.Add(x, y, Names[i].ToString()));
            plane.Path($"vector {Names[i]}", [Origin, (x, y)]);
        }
        JsonElement asked = input.GetProperty("query");
        double qx = asked.GetProperty("vector")[0].GetDouble();
        double qy = asked.GetProperty("vector")[1].GetDouble();
        int query = plane.Add(qx, qy, "q", "diamond");
        plane.Mark(query, "target");
        plane.Path("query vector", [Origin, (qx, qy)], state: "target");
        t.Set("query", asked.GetProperty("text").GetString());
        int k = input.GetProperty("k").GetInt32();
        t.Set("k", k);

        List<int> best = TopK(plane, table, query, points, k);
        for (int rank = 0; rank < best.Count; rank++)
        {
            int i = best[rank];
            table.Set(i, Rank, rank + 1);
            table.Mark(i, Rank, "path");
            plane.Mark(points[i], "path");
            plane.Path($"vector {Names[i]}", [Origin, (plane.X(points[i]), plane.Y(points[i]))], state: "path");
        }
        t.Set("top k", string.Join(", ", best.Select(i => Names[i])));
    }
}
