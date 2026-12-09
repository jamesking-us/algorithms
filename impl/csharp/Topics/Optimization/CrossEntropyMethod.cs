// Cross-entropy method: sample from a Gaussian, keep the best samples, refit the Gaussian to them, repeat.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class CrossEntropyMethod
{
    public readonly record struct Hill(double Cx, double Cy, double Tall, double Wide);

    private const int Outline = 24; // corners of the polygon drawn for the Gaussian's outline

    /// <summary>The landscape: a sum of smooth hills. Higher is better.</summary>
    public static double Height(IReadOnlyList<Hill> hills, double x, double y)
    {
        double total = 0.0;
        foreach (Hill hill in hills)
        {
            double dx = x - hill.Cx;
            double dy = y - hill.Cy;
            total += hill.Tall * Fmath.Exp(-(dx * dx + dy * dy) / (2.0 * hill.Wide * hill.Wide));
        }
        return total;
    }

    /// <summary>
    /// The square root by Newton's iteration, written out so that all four languages get the same digits.
    /// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
    /// spreads and radii met here. In your own code, call Math.Sqrt.
    /// </summary>
    public static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 60; step++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /// <summary>Two independent standard normal numbers from two uniform ones (the Box-Muller transform).</summary>
    public static (double X, double Y) GaussianPair(Prng prng)
    {
        double u = 1.0 - prng.NextDouble(); // in (0, 1], so its logarithm is finite
        double v = prng.NextDouble();
        double radius = SquareRoot(-2.0 * Fmath.Log(u));
        double angle = 2.0 * Fmath.Pi * v;
        return (radius * Fmath.Cos(angle), radius * Fmath.Sin(angle));
    }

    /// <summary>The ellipse two spreads out from the mean along each axis: most samples land inside it.</summary>
    private static List<(double X, double Y)> Ellipse(double mx, double my, double sx, double sy)
    {
        var points = new List<(double X, double Y)>();
        for (int k = 0; k < Outline; k++)
        {
            double angle = 2.0 * Fmath.Pi * k / Outline;
            points.Add((mx + 2.0 * sx * Fmath.Cos(angle), my + 2.0 * sy * Fmath.Sin(angle)));
        }
        return points;
    }

    /// <summary>Sample numbers from the highest value to the lowest. Of equal values the earlier sample comes first.</summary>
    public static int[] BestFirst(IReadOnlyList<double> values)
    {
        int[] order = Enumerable.Range(0, values.Count).ToArray();
        for (int i = 1; i < order.Length; i++)
        {
            for (int k = i; k > 0 && values[order[k]] > values[order[k - 1]]; k--)
            {
                (order[k], order[k - 1]) = (order[k - 1], order[k]);
            }
        }
        return order;
    }

    /// <summary>Run the given number of generations. Return the final mean.</summary>
    public static (double X, double Y) CrossEntropy(TracedPlane plane, TracedPlot chart, Tracer t, IReadOnlyList<Hill> hills,
        (double X, double Y) mean, (double X, double Y) spread, int samples, int elite, double smoothing, int generations,
        Prng prng)
    {
        (double mx, double my) = mean;
        (double sx, double sy) = spread;
        int centre = plane.Add(mx, my, label: "mean", shape: "diamond");
        plane.Path("two spreads", Ellipse(mx, my, sx, sy), closed: true, state: "frontier");
        List<int> population = [];

        for (int generation = 1; generation <= generations; generation++)
        {
            t.Set("generation", generation);
            plane.RemoveAll(population);
            // Sample a generation from the current Gaussian, kept on the map.
            population = [];
            var values = new List<double>();
            for (int s = 0; s < samples; s++)
            {
                (double zx, double zy) = GaussianPair(prng);
                double x = Math.Min(Math.Max(mx + sx * zx, plane.XMin), plane.XMax);
                double y = Math.Min(Math.Max(my + sy * zy, plane.YMin), plane.YMax);
                population.Add(plane.Add(x, y));
                values.Add(Height(hills, x, y));
            }

            // Keep the elite: the best `elite` samples.
            int[] order = BestFirst(values);
            int[] chosen = order[..elite];
            plane.MarkAll(chosen.Select(i => population[i]), "done");
            plane.MarkAll(order[elite..].Select(i => population[i]), "rejected");
            chart.Add("best sample", generation, values[order[0]]);

            // Refit: the mean and spread of the elite, blended with the old ones by the smoothing weight.
            double sumX = 0.0;
            double sumY = 0.0;
            foreach (int i in chosen)
            {
                sumX += plane.X(population[i]);
                sumY += plane.Y(population[i]);
            }
            double fitX = sumX / elite;
            double fitY = sumY / elite;
            double squareX = 0.0;
            double squareY = 0.0;
            foreach (int i in chosen)
            {
                double dx = plane.X(population[i]) - fitX;
                double dy = plane.Y(population[i]) - fitY;
                squareX += dx * dx;
                squareY += dy * dy;
            }
            mx = smoothing * fitX + (1.0 - smoothing) * mx;
            my = smoothing * fitY + (1.0 - smoothing) * my;
            sx = smoothing * SquareRoot(squareX / elite) + (1.0 - smoothing) * sx;
            sy = smoothing * SquareRoot(squareY / elite) + (1.0 - smoothing) * sy;
            plane.Move(centre, mx, my);
            plane.Path("two spreads", Ellipse(mx, my, sx, sy), closed: true, state: "frontier");
            t.Set("spread x", sx);
            t.Set("spread y", sy);
            chart.Add("height at the mean", generation, Height(hills, mx, my));
        }

        plane.Mark(centre, "path");
        return (mx, my);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<Hill> hills = input.GetProperty("hills").EnumerateArray()
            .Select(h => new Hill(h[0].GetDouble(), h[1].GetDouble(), h[2].GetDouble(), h[3].GetDouble()))
            .ToList();
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(33, 33, (x, y) => Height(hills, x, y), relief: true);
        t.Legend("done", "Elite");
        t.Legend("rejected", "Not elite");
        t.Legend("frontier", "Two spreads from the mean");
        TracedPlot chart = t.Plot("progress", ["best sample", "height at the mean"], "generation", "height");
        JsonElement mean = input.GetProperty("mean");
        JsonElement spread = input.GetProperty("spread");
        CrossEntropy(plane, chart, t, hills, (mean[0].GetDouble(), mean[1].GetDouble()),
            (spread[0].GetDouble(), spread[1].GetDouble()), input.GetProperty("samples").GetInt32(),
            input.GetProperty("elite").GetInt32(), input.GetProperty("smoothing").GetDouble(),
            input.GetProperty("generations").GetInt32(), new Prng(input.GetProperty("seed").GetUInt64()));
    }
}
