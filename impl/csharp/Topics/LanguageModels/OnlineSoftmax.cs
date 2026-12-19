// Online softmax: the softmax of a row of attention scores, and the attention output it weights, computed
// in one pass over the scores, a tile at a time. A running maximum keeps every exponent at or below zero; a
// running sum and a running output are kept relative to that maximum and rescaled by exp(old - new) whenever
// it grows. The whole row of scores is never needed at once, which is what lets tiled attention kernels keep
// only one tile in fast memory. The result is checked against the ordinary two-pass computation.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class OnlineSoftmax
{
    private const int Max = 0, Rescale = 1, Sum = 2, Out1 = 3, Out2 = 4; // the columns of the running table
    private static readonly string[] Columns = ["max m", "rescale", "sum l", "out 1", "out 2"];
    private const double LargestExponent = 709.0; // exp of anything larger is beyond the largest double, about 1.8e308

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

    /// <summary>How big a rescale factor is, for a note.</summary>
    private static string SizeOf(double factor)
    {
        if (factor >= 0.01)
        {
            return " = " + Decimal(factor);
        }
        if (factor == 0.0)
        {
            return ", which is 0 in a double: the earlier terms vanish";
        }
        return ", less than 0.01";
    }

    /// <summary>
    /// One pass over the scores, tile at a time. Returns the final maximum m, the sum l of exp(score - m)
    /// and the output o, the sum of exp(score - m) times each value row; the attention output is o / l.
    /// </summary>
    public static (double M, double Total, double[] Out) OnlinePass(TracedArray scores, TracedGrid values, int tile, TracedGrid running, Tracer t)
    {
        int n = scores.Length;
        double m = 0.0;
        double total = 0.0;
        double[] output = [0.0, 0.0];
        int rescales = 0;
        for (int start = 0; start < n; start += tile)
        {
            int end = Math.Min(start + tile, n) - 1;
            scores.Range("tile", start, end);
            int row = running.AddRow(end > start ? $"{start + 1}-{end + 1}" : (start + 1).ToString());
            var seen = new List<int>(); // the tile is read once
            for (int i = start; i <= end; i++)
            {
                seen.Add(scores.Get(i));
            }
            int tileMax = seen[0];
            foreach (int s in seen)
            {
                tileMax = Math.Max(tileMax, s);
            }
            if (start == 0)
            {
                m = tileMax;
                running.SetText(row, Rescale, "-");
            }
            else if (tileMax > m)
            {
                double factor = Fmath.Exp(m - tileMax); // the old terms were relative to m, they must be relative to tileMax
                t.Note($"The maximum grows from {Decimal(m)} to {tileMax}: everything summed so far is multiplied "
                    + $"by exp({Decimal(m)} - {tileMax}){SizeOf(factor)}");
                m = tileMax;
                total *= factor;
                output[0] *= factor;
                output[1] *= factor;
                rescales++;
                running.SetReal(row, Rescale, factor);
                running.Mark(row, Rescale, "active");
            }
            else
            {
                running.SetText(row, Rescale, "-");
            }
            for (int k = 0; k < seen.Count; k++)
            {
                double weight = Fmath.Exp(seen[k] - m); // never more than 1: the exponent is at most 0
                int v1 = values.Get(start + k, 0);
                int v2 = values.Get(start + k, 1);
                total += weight;
                output[0] += weight * v1;
                output[1] += weight * v2;
            }
            running.SetReal(row, Max, m);
            running.SetReal(row, Sum, total);
            running.SetReal(row, Out1, output[0]);
            running.SetReal(row, Out2, output[1]);
        }
        scores.Range("tile", 1, 0);
        t.Set("rescales", rescales);
        return (m, total, output);
    }

    /// <summary>
    /// The ordinary computation, for checking: find the maximum, then sum exp(score - maximum) and the
    /// weighted values, then divide.
    /// </summary>
    public static double[] TwoPass(int[] scores, int[][] values)
    {
        int m = scores[0];
        foreach (int s in scores)
        {
            m = Math.Max(m, s);
        }
        double total = 0.0;
        double[] output = [0.0, 0.0];
        for (int i = 0; i < scores.Length; i++)
        {
            double weight = Fmath.Exp(scores[i] - m);
            total += weight;
            output[0] += weight * values[i][0];
            output[1] += weight * values[i][1];
        }
        return [output[0] / total, output[1] / total];
    }

    /// <summary>The softmax itself, from the final m and l: this needs a second read of every score.</summary>
    public static List<double> Probabilities(TracedArray scores, TracedGrid values, double m, double total, int column)
    {
        var result = new List<double>();
        for (int i = 0; i < scores.Length; i++)
        {
            double p = Fmath.Exp(scores.Get(i) - m) / total;
            values.SetReal(i, column, p);
            result.Add(p);
        }
        return result;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Rescaled");
        int[] rawScores = input.GetProperty("scores").EnumerateArray().Select(x => x.GetInt32()).ToArray();
        int[][] rawValues = input.GetProperty("values").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(x => x.GetInt32()).ToArray()).ToArray();
        int tile = input.GetProperty("tile").GetInt32();
        int n = rawScores.Length;
        List<string> labels = Enumerable.Range(1, n).Select(i => $"k{i}").ToList();
        TracedArray scores = t.LabelledArray("scores", rawScores, labels);
        TracedGrid values = t.Table("values", labels, ["v1", "v2", "weight"]);
        for (int i = 0; i < n; i++)
        {
            values.Set(i, 0, rawValues[i][0]);
            values.Set(i, 1, rawValues[i][1]);
        }
        TracedGrid running = t.Table("running", new List<string>(), Columns);
        t.Set("tile size", tile);
        int largest = rawScores[0];
        foreach (int s in rawScores)
        {
            largest = Math.Max(largest, s);
        }
        if (largest > LargestExponent)
        {
            int digits = (int)(largest / Fmath.Log(10.0));
            t.Note($"A naive softmax would start with exp({largest}), about 10^{digits}: beyond the largest double "
                + "(about 1.8 x 10^308). It overflows to infinity and infinity / infinity is not a number. "
                + "Subtracting the maximum first keeps every exponent at or below 0");
        }
        (double m, double total, double[] output) = OnlinePass(scores, values, tile, running, t);
        double[] result = [output[0] / total, output[1] / total];
        int row = running.AddRow("o / l");
        running.SetReal(row, Out1, result[0]);
        running.SetReal(row, Out2, result[1]);
        running.Mark(row, Out1, "done");
        running.Mark(row, Out2, "done");
        double[] expected = TwoPass(rawScores, rawValues);
        double gap = Math.Max(Math.Abs(result[0] - expected[0]), Math.Abs(result[1] - expected[1]));
        string agreement = gap < 1e-12 ? "equal to 12 decimal places" : "different";
        t.Note($"Attention output ({Decimal(result[0])}, {Decimal(result[1])}) after one pass; the two-pass "
            + $"computation gives ({Decimal(expected[0])}, {Decimal(expected[1])}): {agreement}. "
            + "The weights themselves need a second read of the scores");
        Probabilities(scores, values, m, total, 2);
    }
}
