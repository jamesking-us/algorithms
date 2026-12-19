// Product quantization: compress vectors for nearest-neighbour search. Each vector is cut into a few parts;
// k-means over each part separately gives a small codebook of centroids, and a vector is stored as the number of
// the nearest centroid in each part, a few small numbers in place of all its coordinates. To search, the squared
// distance from the query's part to every centroid of that part goes in a lookup table once; the distance to any
// stored vector is then the sum of one table entry per part (asymmetric distance: the query is not compressed).
// The ranking this gives is compared with exact search.
//
// The plane shows the first part only (its first two coordinates): its points coloured by code, its centroids and
// the query. The other parts are trained the same way without being drawn.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class ProductQuantization
{
    private const double Low = 0.0, High = 10.0; // the range the data is drawn from

    /// <summary>The squared Euclidean distance between two vectors of the same length.</summary>
    public static double Squared(double[] a, double[] b)
    {
        double total = 0.0;
        for (int k = 0; k < a.Length; k++)
        {
            double d = a[k] - b[k];
            total += d * d;
        }
        return total;
    }

    /// <summary>Part m of a vector: its coordinates m*width to (m+1)*width - 1.</summary>
    private static double[] PartOf(double[] v, int m, int width) => v[(m * width)..((m + 1) * width)];

    /// <summary>The centroid closest to the point; the first of them if several are equally close.</summary>
    public static int Nearest(double[] point, List<double[]> centroids)
    {
        int best = 0;
        double bestDistance = Squared(point, centroids[0]);
        for (int c = 1; c < centroids.Count; c++)
        {
            double distance = Squared(point, centroids[c]);
            if (distance < bestDistance)
            {
                (best, bestDistance) = (c, distance);
            }
        }
        return best;
    }

    /// <summary>Vector numbers from the nearest to the farthest; equal distances keep their order.</summary>
    public static List<int> Ranked(double[] distances)
    {
        var order = new List<int>();
        for (int i = 0; i < distances.Length; i++)
        {
            int k = order.Count;
            while (k > 0 && distances[order[k - 1]] > distances[i])
            {
                k--;
            }
            order.Insert(k, i);
        }
        return order;
    }

    /// <summary>One vector: around a randomly chosen centre, or anywhere in the range.</summary>
    public static double[] Draw(Prng prng, int dims, bool clustered, List<double[]> centres, double spread)
    {
        double[] v = new double[dims];
        if (clustered)
        {
            double[] centre = centres[prng.NextInt(centres.Count)];
            for (int k = 0; k < dims; k++)
            {
                v[k] = centre[k] + spread * prng.NextGaussian();
            }
        }
        else
        {
            for (int k = 0; k < dims; k++)
            {
                v[k] = Low + (High - Low) * prng.NextDouble();
            }
        }
        return v;
    }

    /// <summary>
    /// Lloyd's k-means, started from k distinct points chosen at random. With a plane, the points' groups and
    /// the centroids are shown as they change.
    /// </summary>
    public static (List<double[]> Centroids, int[] Codes) KMeans(List<double[]> points, int k, int iterations, Prng prng,
        TracedPlane? plane, Tracer t)
    {
        var starts = new List<int>();
        while (starts.Count < k)
        {
            int i = prng.NextInt(points.Count);
            if (!starts.Contains(i))
            {
                starts.Add(i);
            }
        }
        List<double[]> centroids = starts.Select(i => (double[])points[i].Clone()).ToList();
        var shown = new List<int>();
        if (plane is not null)
        {
            for (int c = 0; c < k; c++)
            {
                shown.Add(plane.Add(centroids[c][0], centroids[c][1], $"c{c}", "diamond"));
            }
        }
        int[] codes = Enumerable.Repeat(-1, points.Count).ToArray();
        for (int iteration = 1; iteration <= iterations; iteration++)
        {
            int changed = 0;
            for (int i = 0; i < points.Count; i++)
            {
                int code = Nearest(points[i], centroids);
                if (code != codes[i])
                {
                    codes[i] = code;
                    changed++;
                    plane?.Group(i, code);
                }
            }
            if (plane is not null)
            {
                t.Set("iteration", iteration);
                t.Set("codes changed", changed);
            }
            if (changed == 0)
            {
                break;
            }
            for (int c = 0; c < k; c++)
            {
                int members = 0;
                double[] mean = new double[centroids[c].Length];
                for (int i = 0; i < points.Count; i++)
                {
                    if (codes[i] == c)
                    {
                        members++;
                        for (int d = 0; d < mean.Length; d++)
                        {
                            mean[d] += points[i][d];
                        }
                    }
                }
                if (members > 0) // an empty cluster keeps its centroid
                {
                    centroids[c] = mean.Select(x => x / members).ToArray();
                    plane?.Move(shown[c], centroids[c][0], centroids[c][1]);
                }
            }
        }
        return (centroids, codes);
    }

    /// <summary>For one more query, untraced: how many of the true top nearest vectors the codes also rank in the top.</summary>
    public static int Overlap(double[] query, List<double[]> vectors, List<List<double[]>> codebooks, List<int[]> codes, int top)
    {
        int parts = codebooks.Count;
        int width = query.Length / parts;
        double[] approximate = new double[vectors.Count];
        double[] exact = new double[vectors.Count];
        for (int i = 0; i < vectors.Count; i++)
        {
            for (int m = 0; m < parts; m++)
            {
                approximate[i] += Squared(PartOf(query, m, width), codebooks[m][codes[m][i]]);
            }
            exact[i] = Squared(vectors[i], query);
        }
        List<int> truth = Ranked(exact).Take(top).ToList();
        return Ranked(approximate).Take(top).Count(truth.Contains);
    }

    /// <summary>The number to two decimal places without trailing zeros, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        long hundredths = (long)(Math.Abs(value) * 100.0 + 0.5);
        string text = (hundredths / 100).ToString();
        if (hundredths % 100 != 0)
        {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0)
            {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Among the true nearest");
        t.Legend("rejected", "Not among the true nearest");
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        int count = input.GetProperty("count").GetInt32();
        int dims = input.GetProperty("dims").GetInt32();
        int parts = input.GetProperty("parts").GetInt32();
        int k = input.GetProperty("centroids").GetInt32();
        int width = dims / parts;
        bool clustered = input.GetProperty("data").GetString() == "clustered";
        double spread = input.GetProperty("spread").GetDouble();
        var centres = new List<double[]>();
        for (int c = 0; c < input.GetProperty("clusters").GetInt32(); c++)
        {
            double[] centre = new double[dims];
            for (int d = 0; d < dims; d++)
            {
                centre[d] = Low + 1.0 + (High - Low - 2.0) * prng.NextDouble();
            }
            centres.Add(centre);
        }
        var vectors = new List<double[]>();
        for (int i = 0; i < count; i++)
        {
            vectors.Add(Draw(prng, dims, clustered, centres, spread));
        }
        double[] query = Draw(prng, dims, clustered, centres, spread);
        List<string> names = Enumerable.Range(1, count).Select(i => $"v{i}").ToList();
        TracedPlane plane = t.Plane("part 1", input.GetProperty("plane"));
        for (int i = 0; i < count; i++)
        {
            plane.Add(vectors[i][0], vectors[i][1], names[i]);
        }
        int q = plane.Add(query[0], query[1], "q", "diamond");
        plane.Mark(q, "target");
        // Train one codebook per part; only the first is drawn.
        var codebooks = new List<List<double[]>>();
        var codes = new List<int[]>();
        for (int m = 0; m < parts; m++)
        {
            List<double[]> sub = vectors.Select(v => PartOf(v, m, width)).ToList();
            if (m == 1)
            {
                t.Note($"Part 1 has its {k} centroids. The other parts are trained the same way, without being drawn");
            }
            (List<double[]> centroids, int[] partCodes) = KMeans(sub, k, input.GetProperty("iterations").GetInt32(), prng,
                m == 0 ? plane : null, t);
            codebooks.Add(centroids);
            codes.Add(partCodes);
        }
        List<string> partNames = Enumerable.Range(1, parts).Select(m => $"part {m}").ToList();
        TracedGrid stored = t.Table("codes", names, [.. partNames, "PQ", "exact"]);
        for (int i = 0; i < count; i++)
        {
            for (int m = 0; m < parts; m++)
            {
                stored.Set(i, m, codes[m][i]);
            }
        }
        t.Note($"Each vector of {dims} numbers is now stored as {parts} codes of 0 to {k - 1}");
        TracedGrid lookup = t.Table("query to centroids", partNames, Enumerable.Range(0, k).Select(c => $"c{c}").ToList());
        for (int m = 0; m < parts; m++)
        {
            double[] part = PartOf(query, m, width);
            for (int c = 0; c < k; c++)
            {
                lookup.SetReal(m, c, Squared(part, codebooks[m][c]));
            }
        }
        double[] approximate = new double[count];
        double[] exact = new double[count];
        for (int i = 0; i < count; i++)
        {
            for (int m = 0; m < parts; m++)
            {
                approximate[i] += lookup.GetReal(m, codes[m][i]);
            }
            stored.SetReal(i, parts, approximate[i]);
            exact[i] = Squared(vectors[i], query);
            stored.SetReal(i, parts + 1, exact[i]);
        }
        List<int> byPq = Ranked(approximate);
        List<int> byExact = Ranked(exact);
        int top = input.GetProperty("top").GetInt32();
        TracedGrid results = t.Table("nearest", Enumerable.Range(1, top).Select(r => r.ToString()).ToList(), ["exact", "PQ"]);
        List<int> trueTop = byExact.Take(top).ToList();
        int found = 0;
        for (int r = 0; r < top; r++)
        {
            results.SetText(r, 0, names[byExact[r]]);
            results.SetText(r, 1, names[byPq[r]]);
            if (trueTop.Contains(byPq[r]))
            {
                found++;
                results.Mark(r, 1, "target");
            }
            else
            {
                results.Mark(r, 1, "rejected");
            }
        }
        plane.Mark(byExact[0], "target");
        t.Note($"Of the {top} true nearest vectors, product quantization ranks {found} in its top {top}, "
            + $"reading {parts} table entries per vector instead of {dims} coordinates");
        int others = input.GetProperty("more_queries").GetInt32();
        int total = 0;
        for (int j = 0; j < others; j++)
        {
            total += Overlap(Draw(prng, dims, clustered, centres, spread), vectors, codebooks, codes, top);
        }
        t.Note($"Over {others} more queries drawn the same way, it ranks {Decimal((double)total / others)} of the true {top} "
            + $"in its top {top} on average");
    }
}
