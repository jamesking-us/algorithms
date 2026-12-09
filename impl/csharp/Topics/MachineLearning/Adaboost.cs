// AdaBoost: train one-question classifiers in turn, each on the points the ones before it got wrong, and let them vote.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class Adaboost
{
    private static readonly string[] Axes = ["x", "y"];

    /// <summary>Predicts `Sign` (+1 or -1) where the coordinate on `Axis` is below the threshold, and the opposite elsewhere.</summary>
    public readonly record struct Stump(int Axis, double Threshold, int Sign)
    {
        public int Predict(double x, double y) => (Axis == 0 ? x : y) < Threshold ? Sign : -Sign;
    }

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

    /// <summary>The stump as a rule, such as "x &lt; 3.5 is +".</summary>
    private static string Describe(Stump stump) =>
        Axes[stump.Axis] + " < " + Decimal(stump.Threshold) + " is " + (stump.Sign > 0 ? "+" : "-");

    /// <summary>The stump with the smallest weighted error, and that error. Null if every point is in the same place.</summary>
    /// <remarks>
    /// Thresholds lie halfway between neighbouring values on each axis; each is tried both ways
    /// round. Of equally good stumps the first one tried wins.
    /// </remarks>
    public static (Stump? Stump, double Error) BestStump(List<double> xs, List<double> ys, List<int> labels, double[] weights)
    {
        Stump? best = null;
        double bestError = 0.0;
        for (int axis = 0; axis < 2; axis++)
        {
            List<double> values = (axis == 0 ? xs : ys).Distinct().Order().ToList();
            for (int k = 0; k + 1 < values.Count; k++)
            {
                double threshold = (values[k] + values[k + 1]) / 2.0;
                foreach (int sign in new[] { 1, -1 })
                {
                    var stump = new Stump(axis, threshold, sign);
                    double error = 0.0;
                    for (int i = 0; i < xs.Count; i++)
                    {
                        if (stump.Predict(xs[i], ys[i]) != labels[i])
                        {
                            error += weights[i];
                        }
                    }
                    if (best is null || error < bestError)
                    {
                        best = stump;
                        bestError = error;
                    }
                }
            }
        }
        return (best, bestError);
    }

    /// <summary>The weighted vote at a position: positive means class +, negative class -.</summary>
    public static double Score(List<Stump> stumps, List<double> alphas, double x, double y)
    {
        double total = 0.0;
        for (int k = 0; k < stumps.Count; k++)
        {
            total += alphas[k] * stumps[k].Predict(x, y);
        }
        return total;
    }

    private static List<(double X, double Y)> Boundary(TracedPlane plane, Stump stump) =>
        stump.Axis == 0
            ? [(stump.Threshold, plane.YMin), (stump.Threshold, plane.YMax)]
            : [(plane.XMin, stump.Threshold), (plane.XMax, stump.Threshold)];

    /// <summary>Boost stumps for up to <paramref name="rounds"/> rounds. Return the stumps and their votes.</summary>
    public static (List<Stump> Stumps, List<double> Alphas) Boost(TracedPlane plane, TracedGrid table, TracedPlot chart,
        Tracer t, List<int> points, List<int> labels, int rounds)
    {
        int n = points.Count;
        List<double> xs = points.Select(p => plane.X(p)).ToList();
        List<double> ys = points.Select(p => plane.Y(p)).ToList();
        double[] weights = new double[n];
        Array.Fill(weights, 1.0 / n);
        for (int i = 0; i < n; i++)
        {
            table.SetReal(0, i, weights[i]);
        }
        var stumps = new List<Stump>();
        var alphas = new List<double>();
        for (int round = 1; round <= rounds; round++)
        {
            t.Set("round", round);
            (Stump? found, double error) = BestStump(xs, ys, labels, weights);
            if (found is not Stump stump)
            {
                t.Note("Every point is in the same place, so no stump can split them");
                break;
            }
            t.Set("weighted error", error);
            if (error >= 0.5)
            {
                t.Note("No stump does better than a coin toss on these weights, so boosting stops");
                break;
            }
            // The stump's say in the vote: large when its weighted error is small.
            double alpha = 0.5 * Fmath.Log((1.0 - error) / Math.Max(error, 1e-10));
            t.Set("alpha", alpha);
            stumps.Add(stump);
            alphas.Add(alpha);
            plane.Path("round " + round + ": " + Describe(stump), Boundary(plane, stump));

            // Reweight: mistakes are multiplied by e^alpha, hits by e^-alpha, then all are scaled to sum to one.
            var wrong = new List<int>();
            var right = new List<int>();
            double total = 0.0;
            for (int i = 0; i < n; i++)
            {
                int vote = stump.Predict(xs[i], ys[i]);
                if (vote != labels[i])
                {
                    wrong.Add(points[i]);
                }
                else
                {
                    right.Add(points[i]);
                }
                weights[i] *= Fmath.Exp(-alpha * labels[i] * vote);
                total += weights[i];
            }
            for (int i = 0; i < n; i++)
            {
                weights[i] /= total;
                table.SetReal(0, i, weights[i]);
            }
            plane.MarkAll(right, "idle");
            plane.MarkAll(wrong, "target");

            plane.SetField(21, 21, (x, y) => Score(stumps, alphas, x, y));
            int mistakes = 0;
            for (int i = 0; i < n; i++)
            {
                if ((Score(stumps, alphas, xs[i], ys[i]) > 0.0 ? 1 : -1) != labels[i])
                {
                    mistakes++;
                }
            }
            chart.Add("weighted error", round, error);
            chart.Add("vote's error", round, (double)mistakes / n);
            if (error == 0.0)
            {
                t.Note("This stump alone classifies every point correctly, so there is nothing left to boost");
                break;
            }
        }
        return (stumps, alphas);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Misclassified");
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        var labels = new List<int>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            int label = item[2].GetInt32();
            int point = plane.Add(item[0].GetDouble(), item[1].GetDouble(), (points.Count + 1).ToString());
            plane.Group(point, label);
            points.Add(point);
            labels.Add(label == 1 ? 1 : -1);
        }
        TracedGrid table = t.Table("weights", ["weight"], points.Select((_, i) => (i + 1).ToString()).ToList());
        TracedPlot chart = t.Plot("error", ["weighted error", "vote's error"], "round", "error");
        (List<Stump> stumps, List<double> alphas) = Boost(plane, table, chart, t, points, labels,
            input.GetProperty("rounds").GetInt32());

        // The final classifier is the weighted vote; show which points it still gets wrong.
        var wrong = new List<int>();
        for (int i = 0; i < points.Count; i++)
        {
            if ((Score(stumps, alphas, plane.X(points[i]), plane.Y(points[i])) > 0.0 ? 1 : -1) != labels[i])
            {
                wrong.Add(points[i]);
            }
        }
        plane.MarkAll(points, "idle");
        plane.MarkAll(wrong, "target");
        t.Set("vote's mistakes", wrong.Count);
    }
}
