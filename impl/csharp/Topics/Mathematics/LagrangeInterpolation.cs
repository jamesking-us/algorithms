// Lagrange interpolation: the one polynomial of lowest degree through a set of points, built as a sum of basis polynomials.
//
// The basis polynomial L_i is 1 at the i-th point's x and 0 at every other point's x. Scaled by y_i, it
// passes through point i and vanishes at the others, so adding the scaled basis polynomials of all the
// points gives a curve through every one of them.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class LagrangeInterpolation
{
    /// <summary>L_i(x): the product over every other node j of (x − x_j) / (x_i − x_j).</summary>
    public static double Basis(List<double> xs, int i, double x)
    {
        double product = 1.0;
        for (int j = 0; j < xs.Count; j++)
        {
            if (j != i)
            {
                product *= (x - xs[j]) / (xs[i] - xs[j]);
            }
        }
        return product;
    }

    /// <summary>Return the interpolating polynomial at each sample x, drawing it as the terms y_i · L_i are added.</summary>
    public static double[] Interpolate(List<double> xs, List<double> ys, List<double> samples, TracedPlane plane, List<int> nodes)
    {
        var total = new double[samples.Count];
        for (int i = 0; i < xs.Count; i++)
        {
            plane.Mark(nodes[i], "active");
            var term = new List<(double X, double Y)>();
            for (int k = 0; k < samples.Count; k++)
            {
                double height = ys[i] * Basis(xs, i, samples[k]);
                term.Add((samples[k], height));
                total[k] += height;
            }
            plane.Path("newest term", term, state: "frontier");
            plane.Path("interpolant", samples.Select((x, k) => (x, total[k])).ToList(), state: "path");
            plane.Mark(nodes[i], "done");
        }
        plane.Path("newest term", []);
        return total;
    }

    /// <summary>Runge's function 1 / (1 + 25x²): smooth, yet hard to interpolate at equally spaced points.</summary>
    public static double Runge(double x) => 1.0 / (1.0 + 25.0 * x * x);

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "The newest term");
        t.Legend("path", "Interpolant");
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var xs = new List<double>();
        var ys = new List<double>();
        bool given = input.TryGetProperty("points", out JsonElement points);
        if (given)
        {
            foreach (JsonElement point in points.EnumerateArray())
            {
                xs.Add(point[0].GetDouble());
                ys.Add(point[1].GetDouble());
            }
        }
        else
        {
            // Samples of Runge's function at n nodes on [-1, 1], equally spaced or at Chebyshev points.
            int n = input.GetProperty("nodes").GetInt32();
            for (int k = 0; k < n; k++)
            {
                double x = input.GetProperty("spacing").GetString() == "chebyshev"
                    ? -Fmath.Cos((2 * k + 1) * Fmath.Pi / (2 * n)) // crowded towards the ends
                    : -1.0 + 2.0 * k / (n - 1);
                xs.Add(x);
                ys.Add(Runge(x));
            }
        }
        const int count = 80;
        var samples = new List<double>();
        for (int k = 0; k <= count; k++)
        {
            samples.Add(plane.XMin + (plane.XMax - plane.XMin) * k / count);
        }
        if (!given)
        {
            plane.Path("Runge's function", samples.Select(x => (x, Runge(x))).ToList());
        }
        var nodes = new List<int>();
        for (int i = 0; i < xs.Count; i++)
        {
            nodes.Add(plane.Add(xs[i], ys[i], $"P{i}"));
        }
        double[] curve = Interpolate(xs, ys, samples, plane, nodes);
        t.Set("degree", xs.Count - 1);
        if (!given)
        {
            double worst = 0.0; // how far the interpolant strays from the function between -1 and 1
            for (int k = 0; k < samples.Count; k++)
            {
                if (-1.0 <= samples[k] && samples[k] <= 1.0)
                {
                    worst = Math.Max(worst, Math.Abs(curve[k] - Runge(samples[k])));
                }
            }
            t.Set("largest error", worst);
        }
    }
}
