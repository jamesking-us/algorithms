// Newton's method: find where a curve crosses zero by following its tangent line, again and again.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class NewtonsMethod
{
    /// <summary>The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k.</summary>
    public static double Value(double[] coefficients, double x)
    {
        double total = 0.0;
        for (int k = coefficients.Length - 1; k >= 0; k--)
        {
            total = total * x + coefficients[k];
        }
        return total;
    }

    /// <summary>The derivative of the polynomial at x: the slope of its tangent line there.</summary>
    public static double Slope(double[] coefficients, double x)
    {
        double total = 0.0;
        for (int k = coefficients.Length - 1; k >= 1; k--)
        {
            total = total * x + k * coefficients[k];
        }
        return total;
    }

    /// <summary>Return an x where the polynomial is within tolerance of zero, or null if the method does not get there.</summary>
    public static double? Newton(double[] coefficients, double x, double tolerance, int maxSteps,
        TracedPlane plane, TracedPlot chart, Tracer t)
    {
        for (int step = 0; step <= maxSteps; step++)
        {
            double y = Value(coefficients, x);
            int point = plane.Add(x, y, $"x{step}");
            chart.Add("estimate", step, x);
            t.Set("x", x);
            t.Set("f(x)", y);
            if (Math.Abs(y) <= tolerance)
            {
                plane.Mark(point, "path");
                return x;
            }
            if (step == maxSteps)
            {
                break;
            }
            double m = Slope(coefficients, x);
            if (m == 0.0)
            {
                t.Note("The tangent here is flat. It never meets the axis, so there is no next estimate.");
                plane.Mark(point, "rejected");
                return null;
            }
            double nextX = x - y / m; // where the tangent line at (x, y) crosses the axis
            plane.Path("tangent", [(x, y), (nextX, 0.0)], state: "active");
            x = nextX;
        }
        t.Note($"Still not at a root after {maxSteps} steps: give up");
        return null;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        double[] coefficients = input.GetProperty("coefficients").EnumerateArray().Select(c => c.GetDouble()).ToArray();
        TracedPlane plane = t.Plane("curve", input.GetProperty("plane"));
        const int samples = 48;
        var curve = new List<(double X, double Y)>();
        for (int k = 0; k <= samples; k++)
        {
            double x = plane.XMin + (plane.XMax - plane.XMin) * k / samples;
            curve.Add((x, Value(coefficients, x)));
        }
        plane.Path("curve", curve);
        plane.Path("axis", [(plane.XMin, 0.0), (plane.XMax, 0.0)]);
        TracedPlot chart = t.Plot("estimates", ["estimate"], "step", "x");
        Newton(coefficients, input.GetProperty("start").GetDouble(), input.GetProperty("tolerance").GetDouble(),
            input.GetProperty("max_steps").GetInt32(), plane, chart, t);
    }
}
