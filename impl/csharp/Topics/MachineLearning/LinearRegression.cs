// Linear regression: fit the line y = w·x + b to points by gradient descent on the mean squared error.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class LinearRegression
{
    /// <summary>The average of the squared vertical distances from the points to the line.</summary>
    public static double MeanSquaredError(IReadOnlyList<double> xs, IReadOnlyList<double> ys, double w, double b)
    {
        double total = 0.0;
        for (int i = 0; i < xs.Count; i++)
        {
            double residual = (w * xs[i] + b) - ys[i];
            total += residual * residual;
        }
        return total / xs.Count;
    }

    /// <summary>How fast the error grows as w grows, and as b grows.</summary>
    private static (double W, double B) Gradient(IReadOnlyList<double> xs, IReadOnlyList<double> ys, double w, double b)
    {
        double sumW = 0.0;
        double sumB = 0.0;
        for (int i = 0; i < xs.Count; i++)
        {
            double residual = (w * xs[i] + b) - ys[i];
            sumW += residual * xs[i];
            sumB += residual;
        }
        return (2.0 * sumW / xs.Count, 2.0 * sumB / xs.Count);
    }

    /// <summary>The least-squares line worked out directly: w = covariance(x, y) / variance(x).</summary>
    public static (double W, double B) ClosedForm(IReadOnlyList<double> xs, IReadOnlyList<double> ys)
    {
        double sumX = 0.0;
        double sumY = 0.0;
        for (int i = 0; i < xs.Count; i++)
        {
            sumX += xs[i];
            sumY += ys[i];
        }
        double meanX = sumX / xs.Count;
        double meanY = sumY / xs.Count;
        if (xs.Min() == xs.Max())
        {
            return (0.0, meanY); // every x is the same: no slope can be measured, so take the flat line
        }
        double covariance = 0.0;
        double variance = 0.0;
        for (int i = 0; i < xs.Count; i++)
        {
            covariance += (xs[i] - meanX) * (ys[i] - meanY);
            variance += (xs[i] - meanX) * (xs[i] - meanX);
        }
        double w = covariance / variance;
        return (w, meanY - w * meanX);
    }

    /// <summary>The two ends of y = w·x + b at the left and right edges of the plane.</summary>
    private static (double X, double Y)[] Line(TracedPlane plane, double w, double b) =>
        [(plane.XMin, w * plane.XMin + b), (plane.XMax, w * plane.XMax + b)];

    /// <summary>Start from a flat line and take <paramref name="steps"/> steps downhill on the error. Return w and b.</summary>
    public static (double W, double B) Fit(TracedPlane plane, TracedPlot chart, Tracer t, IReadOnlyList<double> xs,
        IReadOnlyList<double> ys, double rate, int steps)
    {
        double w = 0.0;
        double b = 0.0;
        plane.Path("fit", Line(plane, w, b));
        chart.Add("error", 0, MeanSquaredError(xs, ys, w, b));
        for (int step = 1; step <= steps; step++)
        {
            (double slopeW, double slopeB) = Gradient(xs, ys, w, b);
            w -= rate * slopeW;
            b -= rate * slopeB;
            plane.Path("fit", Line(plane, w, b));
            t.Set("w", w);
            t.Set("b", b);
            chart.Add("error", step, MeanSquaredError(xs, ys, w, b));
        }
        return (w, b);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        List<double> xs = input.GetProperty("points").EnumerateArray().Select(p => p[0].GetDouble()).ToList();
        List<double> ys = input.GetProperty("points").EnumerateArray().Select(p => p[1].GetDouble()).ToList();
        for (int i = 0; i < xs.Count; i++)
        {
            plane.Add(xs[i], ys[i]);
        }
        TracedPlot chart = t.Plot("error", ["error"], "step", "mean squared error");
        Fit(plane, chart, t, xs, ys, input.GetProperty("learning_rate").GetDouble(), input.GetProperty("steps").GetInt32());
        if (input.GetProperty("compare").GetBoolean())
        {
            (double exactW, double exactB) = ClosedForm(xs, ys);
            plane.Path("exact", Line(plane, exactW, exactB), state: "path");
            t.Set("exact w", exactW);
            t.Set("exact b", exactB);
            t.Note("The exact line is the least-squares answer worked out directly: compare its w and b with the fit");
        }
    }
}
