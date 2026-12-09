// Secant method: find a root by following the line through the last two estimates to where it crosses zero.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class SecantMethod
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

    /// <summary>log10 |y|, the size of f(x) as a power of ten: -6 means f(x) is about 0.000001. Zero counts as 1e-16.</summary>
    public static double Digits(double y) => Fmath.Log(Math.Max(Math.Abs(y), 1e-16)) / Fmath.Log(10.0);

    /// <summary>Return an x where the polynomial is within tolerance of zero, or null if the method does not get there.</summary>
    public static double? Secant(double[] coefficients, double x0, double x1, double tolerance, int maxSteps,
        TracedPlane plane, TracedPlot chart, Tracer t)
    {
        double f0 = Value(coefficients, x0);
        double f1 = Value(coefficients, x1);
        int older = plane.Add(x0, f0, "x0");
        int newer = plane.Add(x1, f1, "x1");
        chart.Add("secant", 1, Digits(f0));
        chart.Add("secant", 2, Digits(f1));
        for (int step = 2; step < maxSteps + 2; step++)
        {
            if (Math.Abs(f1) <= tolerance)
            {
                plane.Mark(newer, "path");
                return x1;
            }
            if (f1 == f0)
            {
                t.Note("The last two points are level: the line through them never meets the axis");
                plane.MarkAll([older, newer], "rejected");
                return null;
            }
            double x2 = x1 - f1 * (x1 - x0) / (f1 - f0); // where the line through (x0, f0) and (x1, f1) crosses the axis
            if (Math.Abs(x2) > 1e6)
            {
                t.Note("The line through the last two points is nearly level and sends the next estimate far away: give up");
                return null;
            }
            plane.Path("secant", [(x0, f0), (x1, f1), (x2, 0.0)], state: "active");
            double f2 = Value(coefficients, x2);
            plane.Mark(older, "visited");
            older = newer;
            newer = plane.Add(x2, f2, $"x{step}");
            chart.Add("secant", step + 1, Digits(f2));
            t.Set("x", x2);
            t.Set("f(x)", f2);
            (x0, f0, x1, f1) = (x1, f1, x2, f2);
        }
        if (Math.Abs(f1) <= tolerance)
        {
            plane.Mark(newer, "path");
            return x1;
        }
        t.Note($"Still not at a root after {maxSteps} steps: give up");
        return null;
    }

    /// <summary>Bisection on the same function, for comparison: only how close each midpoint is to a root is drawn.</summary>
    public static double? Bisection(double[] coefficients, double a, double b, double tolerance, int maxSteps, TracedPlot chart)
    {
        double fa = Value(coefficients, a);
        double fb = Value(coefficients, b);
        chart.Add("bisection", 1, Digits(fa));
        chart.Add("bisection", 2, Digits(fb));
        for (int step = 1; step <= maxSteps; step++)
        {
            double m = a + (b - a) / 2;
            double fm = Value(coefficients, m);
            chart.Add("bisection", step + 2, Digits(fm));
            if (Math.Abs(fm) <= tolerance)
            {
                return m;
            }
            if ((fa < 0.0) == (fm < 0.0))
            {
                (a, fa) = (m, fm);
            }
            else
            {
                b = m;
            }
        }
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
        TracedPlot chart = t.Plot("accuracy", ["secant", "bisection"], "evaluations of f", "log10 |f(x)|");
        double x0 = input.GetProperty("x0").GetDouble();
        double x1 = input.GetProperty("x1").GetDouble();
        double tolerance = input.GetProperty("tolerance").GetDouble();
        Secant(coefficients, x0, x1, tolerance, input.GetProperty("max_steps").GetInt32(), plane, chart, t);
        double f0 = Value(coefficients, x0);
        double f1 = Value(coefficients, x1);
        if (f0 != 0.0 && f1 != 0.0 && (f0 < 0.0) != (f1 < 0.0))
        {
            t.Note("For comparison, bisection on the same function, starting from the same two points");
            Bisection(coefficients, x0, x1, tolerance, input.GetProperty("bisection_steps").GetInt32(), chart);
        }
        else
        {
            t.Note("f has the same sign at both starting points, so bisection could not even start from them");
        }
    }
}
