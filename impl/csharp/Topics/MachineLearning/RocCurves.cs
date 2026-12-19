// ROC curves, AUC and precision-recall: how good is a classifier's score at putting positives above negatives?
//
// Every example has a score and a true class. A threshold turns scores into answers: at or above it, "positive".
// Lowering the threshold from the top score to the bottom one lets the examples in one at a time, and each step
// moves the true positive rate (the share of positives let in) or the false positive rate (the share of negatives
// let in). The ROC curve plots one against the other; the area under it (AUC) is computed by the trapezoid rule and
// checked against its other meaning: the share of positive-negative pairs that the scores put in the right order.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class RocCurves
{
    /// <summary>Scores from 0 to 100, scattered around a mean, rounded to a multiple of `step`. A stand-in
    /// classifier.</summary>
    public static List<int> MakeScores(Prng prng, int count, double mean, double spread, int step)
    {
        var scores = new List<int>();
        for (int n = 0; n < count; n++)
        {
            double value = mean + spread * prng.NextGaussian();
            value = value < 0.0 ? 0.0 : (value > 100.0 ? 100.0 : value);
            int whole = (int)(value + 0.5);
            scores.Add((whole + step / 2) / step * step);
        }
        return scores;
    }

    /// <summary>The examples from the highest score to the lowest; on a tie positives first, then by
    /// number.</summary>
    public static List<int> Ranked(List<int> scores, List<bool> positive)
    {
        var order = Enumerable.Range(0, scores.Count).ToList();
        order.Sort((a, b) =>
        {
            if (scores[a] != scores[b])
            {
                return scores[b].CompareTo(scores[a]);
            }
            if (positive[a] != positive[b])
            {
                return positive[a] ? -1 : 1;
            }
            return a.CompareTo(b);
        });
        return order;
    }

    /// <summary>The other meaning of AUC: the share of (positive, negative) pairs where the positive scores higher,
    /// a tie counting one half. Every pair is compared.</summary>
    public static double PairAuc(List<int> scores, List<bool> positive)
    {
        long halves = 0;
        long pairs = 0;
        for (int p = 0; p < scores.Count; p++)
        {
            if (!positive[p])
            {
                continue;
            }
            for (int n = 0; n < scores.Count; n++)
            {
                if (positive[n])
                {
                    continue;
                }
                pairs++;
                if (scores[p] > scores[n])
                {
                    halves += 2;
                }
                else if (scores[p] == scores[n])
                {
                    halves += 1;
                }
            }
        }
        return halves / (2.0 * pairs);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        int step = input.GetProperty("step").GetInt32();
        int totalPositive = input.GetProperty("positives").GetInt32();
        int totalNegative = input.GetProperty("negatives").GetInt32();
        double spread = input.GetProperty("spread").GetDouble();
        List<int> scores = MakeScores(prng, totalPositive, input.GetProperty("positive_mean").GetDouble(), spread, step);
        scores.AddRange(MakeScores(prng, totalNegative, input.GetProperty("negative_mean").GetDouble(), spread, step));
        List<bool> positive = Enumerable.Range(0, scores.Count).Select(k => k < totalPositive).ToList();
        t.Legend("done", "True positive (let in)");
        t.Legend("rejected", "False positive (let in)");

        List<int> order = Ranked(scores, positive);
        TracedArray bars = t.LabelledArray("scores", order.Select(k => scores[k]), order.Select(k => positive[k] ? "+" : "-").ToList());
        TracedPlane roc = t.Plane("ROC curve", input.GetProperty("plane"));
        roc.Path("chance", [(0.0, 0.0), (1.0, 1.0)], false, "visited");
        roc.Path("ROC", [(0.0, 0.0)], false, "path");
        var curve = new List<(double X, double Y)> { (0.0, 0.0) };
        TracedPlot chart = t.Plot("precision-recall", ["precision"], "recall", "precision", yMin: 0, yMax: 1);
        chart.Reference("share of positives", (double)totalPositive / (totalPositive + totalNegative));

        int truePositives = 0;
        int falsePositives = 0;
        double area = 0.0;
        int i = 0;
        while (i < order.Count)
        {
            int threshold = scores[order[i]];
            t.Set("threshold", threshold);
            // Everything scoring at least the threshold is let in together: tied examples move as one.
            while (i < order.Count && scores[order[i]] == threshold)
            {
                if (positive[order[i]])
                {
                    truePositives++;
                    bars.Mark(i, "done");
                }
                else
                {
                    falsePositives++;
                    bars.Mark(i, "rejected");
                }
                i++;
            }
            bars.Pointer("threshold", i - 1);
            t.Set("true positives", truePositives);
            t.Set("false positives", falsePositives);
            double x = (double)falsePositives / totalNegative;
            double y = (double)truePositives / totalPositive;
            area += (x - curve[^1].X) * (y + curve[^1].Y) / 2.0;
            curve.Add((x, y));
            roc.Extend("ROC", x, y);
            chart.Add("precision", (double)truePositives / totalPositive, (double)truePositives / (truePositives + falsePositives));
        }

        roc.Path("area", [.. curve, (1.0, 0.0)], true, "path", true);
        t.Set("AUC by trapezoids", area);
        t.Set("AUC by pairs", PairAuc(scores, positive));
        t.Note($"The area under the curve is the share of positive-negative pairs the scores put in order, a tie counting half: {totalPositive * totalNegative} pairs, the same number both ways");
        if (totalNegative >= 4 * totalPositive)
        {
            t.Note($"With {totalNegative} negatives to {totalPositive} positives a small false positive rate is still many false positives: the ROC curve looks good while precision falls towards the share of positives");
        }
        else if (area < 0.6)
        {
            t.Note("The curve hugs the diagonal: the scores barely separate the classes, and the area is near one half");
        }
    }
}
