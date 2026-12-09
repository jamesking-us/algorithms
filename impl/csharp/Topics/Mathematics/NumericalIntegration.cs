// Trapezoid and Simpson's rules: estimate the area under a curve from its values at equally spaced points.
//
// The trapezoid rule joins neighbouring points with straight lines. Simpson's rule puts a parabola through
// each pair of panels. Halving the panels keeps every point already used, so only the new midpoints cost
// an evaluation.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class NumericalIntegration
{
    /// <summary>sin x, or a polynomial whose coefficients[k] multiplies x to the power k.</summary>
    public sealed class Function(string kind, double[] coefficients)
    {
        public double At(double x)
        {
            if (kind == "sine")
            {
                return Fmath.Sin(x);
            }
            double total = 0.0;
            for (int k = coefficients.Length - 1; k >= 0; k--)
            {
                total = total * x + coefficients[k];
            }
            return total;
        }

        /// <summary>The area from a to b worked out on paper: from the antiderivative, -cos x or the polynomial's.</summary>
        public double ExactIntegral(double a, double b)
        {
            if (kind == "sine")
            {
                return Fmath.Cos(a) - Fmath.Cos(b);
            }
            return Antiderivative(b) - Antiderivative(a);
        }

        private double Antiderivative(double x)
        {
            double total = 0.0;
            for (int k = coefficients.Length - 1; k >= 0; k--)
            {
                total = total * x + coefficients[k] / (k + 1);
            }
            return total * x;
        }
    }

    /// <summary>h times (half the first value, every value in between, half the last).</summary>
    public static double Trapezoid(List<double> ys, double h)
    {
        double total = (ys[0] + ys[^1]) / 2;
        for (int i = 1; i < ys.Count - 1; i++)
        {
            total += ys[i];
        }
        return total * h;
    }

    /// <summary>h/3 times the values weighted 1, 4, 2, 4, ..., 2, 4, 1. Needs an even number of panels.</summary>
    public static double Simpson(List<double> ys, double h)
    {
        double total = ys[0] + ys[^1];
        for (int i = 1; i < ys.Count - 1; i++)
        {
            total += (i % 2 == 1 ? 4.0 : 2.0) * ys[i];
        }
        return total * h / 3;
    }

    /// <summary>log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16.</summary>
    public static double LogError(double estimate, double exact) =>
        Fmath.Log(Math.Max(Math.Abs(estimate - exact), 1e-16)) / Fmath.Log(10.0);

    /// <summary>The panels as one closed line: up each side, along each straight top, and back along the axis.</summary>
    public static List<(double X, double Y)> TrapezoidOutline(List<double> xs, List<double> ys)
    {
        var outline = new List<(double X, double Y)> { (xs[0], 0.0), (xs[0], ys[0]) };
        for (int i = 1; i < xs.Count; i++)
        {
            outline.Add((xs[i], ys[i]));
            outline.Add((xs[i], 0.0));
            if (i < xs.Count - 1)
            {
                outline.Add((xs[i], ys[i]));
            }
        }
        return outline;
    }

    /// <summary>Each pair of panels topped by the parabola through its three points, drawn as eight short pieces.</summary>
    public static List<(double X, double Y)> SimpsonOutline(List<double> xs, List<double> ys, double h)
    {
        var outline = new List<(double X, double Y)> { (xs[0], 0.0), (xs[0], ys[0]) };
        for (int i = 0; i < xs.Count - 2; i += 2)
        {
            double y0 = ys[i], y1 = ys[i + 1], y2 = ys[i + 2];
            for (int k = 1; k <= 8; k++)
            {
                double s = k / 4.0; // how far along the pair, in panels: 0 at its left end, 2 at its right
                double y = y0 * (s - 1) * (s - 2) / 2 - y1 * s * (s - 2) + y2 * s * (s - 1) / 2;
                outline.Add((xs[i] + s * h, y));
            }
            outline.Add((xs[i + 2], 0.0));
            if (i + 2 < xs.Count - 1)
            {
                outline.Add((xs[i + 2], ys[i + 2]));
            }
        }
        return outline;
    }

    /// <summary>Return the trapezoid and Simpson estimates with maxPanels panels, after showing every halving on the way.</summary>
    public static (double Trapezoid, double Simpson) Integrate(Function f, double a, double b, int maxPanels,
        TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t)
    {
        double exact = f.ExactIntegral(a, b);
        t.Set("exact area", exact);
        var xs = new List<double> { a, b };
        var ys = new List<double> { f.At(a), f.At(b) };
        plane.Add(a, ys[0]);
        plane.Add(b, ys[1]);
        int panels = 1;
        int column = 0;
        (double, double) estimates = (0.0, 0.0);
        while (panels < maxPanels)
        {
            panels *= 2;
            double h = (b - a) / panels;
            // Keep the old points and evaluate f only at the midpoints between them.
            var newXs = new List<double> { a };
            var newYs = new List<double> { ys[0] };
            for (int i = 1; i <= panels; i++)
            {
                if (i % 2 == 0)
                {
                    newXs.Add(xs[i / 2]);
                    newYs.Add(ys[i / 2]);
                }
                else
                {
                    double x = a + i * h;
                    double y = f.At(x);
                    int point = plane.Add(x, y);
                    plane.Probe(point);
                    newXs.Add(x);
                    newYs.Add(y);
                }
            }
            (xs, ys) = (newXs, newYs);
            t.Set("panels", panels);
            t.Set("evaluations of f", panels + 1);
            double byTrapezoid = Trapezoid(ys, h);
            plane.Path("parabolas", []);
            plane.Path("trapezoids", TrapezoidOutline(xs, ys), closed: true, state: "frontier");
            table.SetReal(0, column, byTrapezoid);
            table.SetReal(1, column, Math.Abs(byTrapezoid - exact));
            chart.Add("trapezoid", panels, LogError(byTrapezoid, exact));
            double bySimpson = Simpson(ys, h);
            plane.Path("parabolas", SimpsonOutline(xs, ys, h), closed: true, state: "path");
            table.SetReal(2, column, bySimpson);
            table.SetReal(3, column, Math.Abs(bySimpson - exact));
            chart.Add("Simpson", panels, LogError(bySimpson, exact));
            estimates = (byTrapezoid, bySimpson);
            column++;
        }
        return estimates;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Trapezoids");
        t.Legend("path", "Simpson's parabolas");
        double[] coefficients = input.TryGetProperty("coefficients", out JsonElement listed)
            ? listed.EnumerateArray().Select(c => c.GetDouble()).ToArray()
            : [];
        var f = new Function(input.GetProperty("function").GetString()!, coefficients);
        double a = input.GetProperty("a").GetDouble();
        double b = input.GetProperty("b").GetDouble();
        int maxPanels = input.GetProperty("max_panels").GetInt32();
        TracedPlane plane = t.Plane("curve", input.GetProperty("plane"));
        const int samples = 64;
        var curve = new List<(double X, double Y)>();
        for (int k = 0; k <= samples; k++)
        {
            double x = plane.XMin + (plane.XMax - plane.XMin) * k / samples;
            curve.Add((x, f.At(x)));
        }
        plane.Path("curve", curve);
        plane.Path("axis", [(plane.XMin, 0.0), (plane.XMax, 0.0)]);
        var columns = new List<string>();
        for (int panels = 2; panels <= maxPanels; panels *= 2)
        {
            columns.Add(panels.ToString());
        }
        TracedGrid table = t.Table("estimates", ["trapezoid", "trapezoid error", "Simpson", "Simpson error"], columns);
        TracedPlot chart = t.Plot("errors", ["trapezoid", "Simpson"], "panels", "log10 error");
        Integrate(f, a, b, maxPanels, plane, table, chart, t);
    }
}
