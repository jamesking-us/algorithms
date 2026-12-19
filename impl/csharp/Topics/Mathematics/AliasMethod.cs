// The alias method (Vose's version): rearrange n probabilities into n columns of equal height, each holding
// at most two outcomes, so that a sample takes one uniform column and one biased coin, whatever n is.
//
// Shares are kept exactly as integers: a weight w out of a total W becomes w * n, and a full column is W.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class AliasMethod
{
    /// <summary>The number to two decimal places without trailing zeros, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        long hundredths = (long)Math.Floor(Math.Abs(value) * 100.0 + 0.5);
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

    /// <summary>The rectangle of column i from height lo to height hi.</summary>
    private static (double X, double Y)[] Bar(int i, double lo, double hi) =>
        [(i + 0.1, lo), (i + 0.9, lo), (i + 0.9, hi), (i + 0.1, hi)];

    private static int IndexOf(IReadOnlyList<string> labels, string label)
    {
        for (int i = 0; i < labels.Count; i++)
        {
            if (labels[i] == label) return i;
        }
        return -1;
    }

    /// <summary>
    /// Each column's own share (out of the total weight), its alias (or -1), and the plane points that stand for its
    /// own part and its alias part.
    /// </summary>
    public sealed record Table(int[] Own, int[] Alias, int[] OwnPoint, int[] AliasPoint);

    /// <summary>Vose's construction.</summary>
    public static Table Build(TracedPlane plane, IReadOnlyList<string> labels, int[] weights, Tracer t)
    {
        int n = weights.Length;
        int total = weights.Sum();
        int[] scaled = weights.Select(w => w * n).ToArray(); // the share of each outcome, times n: a full column is `total`
        var table = new Table(new int[n], Enumerable.Repeat(-1, n).ToArray(), Enumerable.Repeat(-1, n).ToArray(),
            Enumerable.Repeat(-1, n).ToArray());
        TracedSymbolStack small = t.SymbolStack("small");
        TracedSymbolStack large = t.SymbolStack("large");
        for (int i = 0; i < n; i++)
        {
            plane.Path(labels[i], Bar(i, 0.0, (double)scaled[i] / total), true, scaled[i] < total ? "frontier" : "visited", true);
        }
        for (int i = 0; i < n; i++)
        {
            if (scaled[i] < total)
            {
                small.Push(labels[i]);
            }
            else
            {
                large.Push(labels[i]);
            }
        }
        t.Note("Each outcome's probability times n is drawn as a bar: a full column is 1. Bars below 1 go on the small " +
               "list, the rest on the large list");
        while (!small.IsEmpty && !large.IsEmpty)
        {
            int lo = IndexOf(labels, small.Pop());
            int hi = IndexOf(labels, large.Pop());
            table.Own[lo] = scaled[lo];
            table.Alias[lo] = hi;
            double top = (double)scaled[lo] / total;
            plane.Path(labels[lo], Bar(lo, 0.0, top), true, "done", true);
            plane.Path($"{labels[hi]} in column {labels[lo]}", Bar(lo, top, 1.0), true, "path", true);
            table.OwnPoint[lo] = plane.Add(lo + 0.5, top / 2, labels[lo]);
            table.AliasPoint[lo] = plane.Add(lo + 0.5, (top + 1.0) / 2, labels[hi], "diamond");
            scaled[hi] = scaled[hi] + scaled[lo] - total; // what the large one gave away to fill the column
            plane.Path(labels[hi], Bar(hi, 0.0, (double)scaled[hi] / total), true, scaled[hi] < total ? "frontier" : "visited", true);
            if (scaled[hi] < total)
            {
                small.Push(labels[hi]);
            }
            else
            {
                large.Push(labels[hi]);
            }
        }
        // Whatever is left is exactly full: the shares always add up to n columns.
        foreach (TracedSymbolStack stack in new[] { large, small })
        {
            while (!stack.IsEmpty)
            {
                int i = IndexOf(labels, stack.Pop());
                table.Own[i] = total;
                plane.Path(labels[i], Bar(i, 0.0, 1.0), true, "done", true);
                table.OwnPoint[i] = plane.Add(i + 0.5, 0.5, labels[i]);
            }
        }
        return table;
    }

    /// <summary>
    /// One draw: a column uniformly at random, then a coin that keeps the column's own outcome with probability
    /// own / total. Returns the outcome and the column.
    /// </summary>
    public static (int Outcome, int Column) Sample(Table table, int total, Prng prng)
    {
        int column = prng.NextInt(table.Own.Length);
        int coin = prng.NextInt(total);
        return (coin < table.Own[column] ? column : table.Alias[column], column);
    }

    /// <summary>
    /// The plain way to draw: a point along the weights laid end to end, found by walking the running sum.
    /// Returns the number of comparisons.
    /// </summary>
    public static int LinearSearch(int[] weights, Prng prng)
    {
        int point = prng.NextInt(weights.Sum());
        int running = 0;
        for (int i = 0; i < weights.Length; i++)
        {
            running += weights[i];
            if (point < running)
            {
                return i + 1;
            }
        }
        return weights.Length;
    }

    /// <summary>Build the table, draw `samples` outcomes from it and return how often each came up.</summary>
    public static int[] Alias(IReadOnlyList<string> labels, int[] weights, int samples, int shown, Prng prng, Tracer t)
    {
        int n = weights.Length;
        int total = weights.Sum();
        double tallest = (double)(weights.Max() * n) / total;
        TracedPlane plane = t.Plane("columns", JsonSerializer.SerializeToElement(new
        {
            x_min = 0, x_max = n, y_min = 0, y_max = 1.15 * Math.Max(1.0, tallest), x_label = "column",
            y_label = "probability times n",
        }));
        plane.Path("full", [(0.0, 1.0), (n, 1.0)]);
        Table table = Build(plane, labels, weights, t);
        t.Note($"Every column is full and holds at most two outcomes. To sample: pick a column (1 in {n}), then keep its " +
               "own outcome with probability equal to its own height, else take its alias");
        int[] counts = new int[n];
        TracedArray histogram = t.LabelledArray("samples", counts, labels);
        for (int k = 0; k < samples; k++)
        {
            if (k == shown)
            {
                t.Note($"Skipping ahead: {samples - shown} more samples, each one column and one coin");
                t.Pause();
            }
            var (outcome, column) = Sample(table, total, prng);
            counts[outcome]++;
            if (k < shown)
            {
                plane.Probe(outcome == column ? table.OwnPoint[column] : table.AliasPoint[column]);
                histogram.Set(outcome, counts[outcome]);
            }
        }
        t.Resume();
        for (int i = 0; i < n; i++)
        {
            histogram.Set(i, counts[i]);
        }
        TracedGrid check = t.Table("check", ["target", "drawn"], labels);
        for (int i = 0; i < n; i++)
        {
            check.Set(0, i, samples * weights[i] / total);
            check.Set(1, i, counts[i]);
        }
        int comparisons = 0;
        for (int k = 0; k < samples; k++)
        {
            comparisons += LinearSearch(weights, prng);
        }
        t.Set("linear search comparisons", comparisons);
        t.Note("The target row is samples x probability, rounded down. Drawing the same number by walking the running " +
               $"sum took {Decimal((double)comparisons / samples)} comparisons per sample on average; the alias table takes one " +
               "column and one coin, however many outcomes there are");
        return counts;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Below 1: small");
        t.Legend("visited", "1 or more: large");
        t.Legend("done", "Own share");
        t.Legend("path", "Alias share");
        var labels = input.GetProperty("labels").EnumerateArray().Select(l => l.GetString()!).ToList();
        int[] weights = input.GetProperty("weights").EnumerateArray().Select(w => w.GetInt32()).ToArray();
        Alias(labels, weights, input.GetProperty("samples").GetInt32(), input.GetProperty("shown").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()), t);
    }
}
