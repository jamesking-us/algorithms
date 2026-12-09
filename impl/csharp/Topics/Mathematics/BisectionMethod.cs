// Bisection method: trap a root between two points where the function has opposite signs, then halve the gap.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class BisectionMethod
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

    /// <summary>Whether two nonzero numbers are both negative or both positive. Comparing signs, unlike p * q > 0, cannot underflow.</summary>
    public static bool SameSign(double p, double q) => (p < 0.0) == (q < 0.0);

    /// <summary>Return an x within tolerance of a root in [a, b], or null if f(a) and f(b) have the same sign.</summary>
    public static double? Bisect(double[] coefficients, double a, double b, double tolerance, int maxSteps,
        TracedPlane plane, TracedPlot chart, Tracer t)
    {
        double fa = Value(coefficients, a);
        double fb = Value(coefficients, b);
        int left = plane.Add(a, fa, "a");
        int right = plane.Add(b, fb, "b");
        plane.Path("bracket", [(a, 0.0), (b, 0.0)], state: "frontier");
        if (fa == 0.0)
        {
            plane.Mark(left, "path");
            return a;
        }
        if (fb == 0.0)
        {
            plane.Mark(right, "path");
            return b;
        }
        if (SameSign(fa, fb))
        {
            plane.MarkAll([left, right], "rejected");
            t.Note("f(a) and f(b) have the same sign, so nothing says a root lies between them: bisection cannot start");
            return null;
        }

        int middle = -1;
        for (int step = 1; step <= maxSteps; step++)
        {
            double m = a + (b - a) / 2;
            double fm = Value(coefficients, m);
            if (middle < 0)
            {
                middle = plane.Add(m, fm, "m", "diamond");
            }
            else
            {
                plane.Move(middle, m, fm);
            }
            plane.Probe(middle);
            double error = (b - a) / 2; // the root lies in [a, b], so it is at most this far from m
            chart.Add("error bound", step, Fmath.Log(error) / Fmath.Log(10.0));
            t.Set("m", m);
            t.Set("f(m)", fm);
            t.Set("error bound", error);
            if (fm == 0.0 || error <= tolerance)
            {
                plane.Mark(middle, "path");
                return m;
            }
            // The sign test: the root is in whichever half still has a change of sign.
            if (SameSign(fa, fm))
            {
                plane.Path("dropped half", [(a, 0.0), (m, 0.0)], state: "rejected");
                (a, fa) = (m, fm);
                plane.Move(left, a, fa);
            }
            else
            {
                plane.Path("dropped half", [(m, 0.0), (b, 0.0)], state: "rejected");
                (b, fb) = (m, fm);
                plane.Move(right, b, fb);
            }
            plane.Path("bracket", [(a, 0.0), (b, 0.0)], state: "frontier");
        }
        t.Note($"Out of steps after {maxSteps} halvings: the root is somewhere in the bracket");
        return a + (b - a) / 2;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        double[] coefficients = input.GetProperty("coefficients").EnumerateArray().Select(c => c.GetDouble()).ToArray();
        t.Legend("frontier", "Bracket");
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
        TracedPlot chart = t.Plot("error", ["error bound"], "step", "log10 error bound");
        Bisect(coefficients, input.GetProperty("a").GetDouble(), input.GetProperty("b").GetDouble(),
            input.GetProperty("tolerance").GetDouble(), input.GetProperty("max_steps").GetInt32(), plane, chart, t);
    }
}
