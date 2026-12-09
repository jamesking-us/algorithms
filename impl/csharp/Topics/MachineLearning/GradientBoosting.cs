// Gradient boosting: fit a one-split tree to what the model still gets wrong, add a fraction of it, and repeat.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class GradientBoosting
{
    /// <summary>A regression tree with one split: `Left` for x below the threshold, `Right` from it on.</summary>
    public readonly record struct Stump(double Threshold, double Left, double Right)
    {
        public double Predict(double x) => x < Threshold ? Left : Right;
    }

    /// <summary>The stump with the smallest squared error on the targets. Null if every x is the same.</summary>
    /// <remarks>
    /// Each side predicts the mean of its targets. A threshold is tried halfway between each two
    /// neighbouring x values; of equally good ones the first wins.
    /// </remarks>
    public static Stump? FitStump(List<double> xs, List<double> targets)
    {
        List<double> values = xs.Distinct().Order().ToList();
        Stump? best = null;
        double bestError = 0.0;
        for (int k = 0; k + 1 < values.Count; k++)
        {
            double threshold = (values[k] + values[k + 1]) / 2.0;
            double leftSum = 0.0;
            int leftCount = 0;
            double rightSum = 0.0;
            int rightCount = 0;
            for (int i = 0; i < xs.Count; i++)
            {
                if (xs[i] < threshold)
                {
                    leftSum += targets[i];
                    leftCount++;
                }
                else
                {
                    rightSum += targets[i];
                    rightCount++;
                }
            }
            var stump = new Stump(threshold, leftSum / leftCount, rightSum / rightCount);
            double error = 0.0;
            for (int i = 0; i < xs.Count; i++)
            {
                double miss = targets[i] - stump.Predict(xs[i]);
                error += miss * miss;
            }
            if (best is null || error < bestError)
            {
                best = stump;
                bestError = error;
            }
        }
        return best;
    }

    /// <summary>What the boosted model predicts at x: the starting constant plus a fraction of every stump, in order.</summary>
    public static double ModelValue(double baseValue, double rate, List<Stump> stumps, double x)
    {
        double value = baseValue;
        foreach (Stump stump in stumps)
        {
            value += rate * stump.Predict(x);
        }
        return value;
    }

    /// <summary>The model as a staircase across the plane: flat between thresholds, a step at each one.</summary>
    private static List<(double X, double Y)> ModelLine(TracedPlane plane, double baseValue, double rate, List<Stump> stumps)
    {
        List<double> thresholds = stumps.Select(stump => stump.Threshold).Distinct().Order().ToList();
        var line = new List<(double X, double Y)>();
        double start = plane.XMin;
        foreach (double threshold in thresholds)
        {
            double step = ModelValue(baseValue, rate, stumps, start);
            line.Add((start, step));
            line.Add((threshold, step));
            start = threshold;
        }
        double value = ModelValue(baseValue, rate, stumps, start);
        line.Add((start, value));
        line.Add((plane.XMax, value));
        return line;
    }

    private static List<(double X, double Y)> StumpLine(TracedPlane plane, Stump stump) =>
        [(plane.XMin, stump.Left), (stump.Threshold, stump.Left), (stump.Threshold, stump.Right), (plane.XMax, stump.Right)];

    private static double MeanSquaredError(List<double> residuals)
    {
        double total = 0.0;
        foreach (double r in residuals)
        {
            total += r * r;
        }
        return total / residuals.Count;
    }

    /// <summary>Boost stumps for squared error. Return the starting constant and the stumps, in the order they were added.</summary>
    public static (double Base, List<Stump> Stumps) Boost(TracedPlane data, TracedPlane errors, TracedPlot chart, Tracer t,
        List<double> xs, List<double> ys, double rate, int rounds)
    {
        // Start from the best constant: the mean.
        double baseValue = 0.0;
        foreach (double y in ys)
        {
            baseValue += y;
        }
        baseValue /= ys.Count;
        var stumps = new List<Stump>();
        data.Path("model", ModelLine(data, baseValue, rate, stumps), state: "path");

        // For squared error the negative gradient is the residual: what is still left to explain.
        var predictions = new List<double>();
        var residuals = new List<double>();
        var points = new List<int>();
        for (int i = 0; i < xs.Count; i++)
        {
            predictions.Add(baseValue);
            residuals.Add(ys[i] - baseValue);
            points.Add(errors.Add(xs[i], residuals[i]));
        }
        chart.Add("error", 0, MeanSquaredError(residuals));

        for (int round = 1; round <= rounds; round++)
        {
            t.Set("round", round);
            Stump? fitted = FitStump(xs, residuals);
            if (fitted is not Stump stump)
            {
                t.Note("Every point has the same x, so no stump can split them: the mean is already the best model");
                break;
            }
            errors.Path("stump", StumpLine(errors, stump), state: "active");
            t.Set("threshold", stump.Threshold);
            stumps.Add(stump);
            // Add a fraction of the stump to the model; every residual shrinks by that much of the stump.
            for (int i = 0; i < xs.Count; i++)
            {
                predictions[i] += rate * stump.Predict(xs[i]);
                residuals[i] = ys[i] - predictions[i];
                errors.Move(points[i], xs[i], residuals[i]);
            }
            data.Path("model", ModelLine(data, baseValue, rate, stumps), state: "path");
            chart.Add("error", round, MeanSquaredError(residuals));
        }
        return (baseValue, stumps);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Model");
        t.Legend("active", "Stump");
        TracedPlane data = t.Plane("data", input.GetProperty("plane"));
        var xs = new List<double>();
        var ys = new List<double>();
        foreach (JsonElement point in input.GetProperty("points").EnumerateArray())
        {
            data.Add(point[0].GetDouble(), point[1].GetDouble());
            xs.Add(point[0].GetDouble());
            ys.Add(point[1].GetDouble());
        }
        TracedPlane errors = t.Plane("residuals", input.GetProperty("residual_plane"));
        TracedPlot chart = t.Plot("error", ["error"], "round", "mean squared error");
        double rate = input.GetProperty("learning_rate").GetDouble();
        t.Set("learning rate", rate);
        Boost(data, errors, chart, t, xs, ys, rate, input.GetProperty("rounds").GetInt32());
    }
}
