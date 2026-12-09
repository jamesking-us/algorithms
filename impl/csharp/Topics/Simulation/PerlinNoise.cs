// Perlin noise: smooth random-looking values from random gradients fixed at the points of a lattice.
//
// Each lattice point gets a random gradient: a slope in one dimension, a unit vector in two. The
// noise at a point between lattice points blends what the gradients of the surrounding lattice
// points predict for it, weighting them with the fade curve 6u^5 - 15u^4 + 10u^3, which is flat at
// both ends so that the pieces join without kinks. The noise is 0 at every lattice point. Adding
// octaves, copies at double the frequency and half the amplitude, gives finer detail.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class PerlinNoise
{
    private const double Tau = 6.283185307179586;

    /// <summary>6u^5 - 15u^4 + 10u^3: 0 at 0 and 1 at 1, with zero slope and curvature at both ends.</summary>
    public static double Fade(double u) => u * u * u * (u * (u * 6.0 - 15.0) + 10.0);

    /// <summary>Noise at x, from 0 to the number of cells: blend the lines through the two nearest lattice points.</summary>
    public static double Noise1D(double[] gradients, double x, bool smooth)
    {
        int i = Math.Min((int)x, gradients.Length - 2);
        double u = x - i;
        double left = gradients[i] * u; // what the gradient at i predicts for x
        double right = gradients[i + 1] * (u - 1.0); // what the gradient at i + 1 predicts
        double weight = smooth ? Fade(u) : u;
        return left + weight * (right - left);
    }

    /// <summary>Noise at (x, y): each corner of the cell contributes its gradient's dot product with the offset to the point.</summary>
    public static double Noise2D((double X, double Y)[,] gradients, double x, double y)
    {
        int cells = gradients.GetLength(0) - 1;
        int i = Math.Min((int)x, cells - 1);
        int j = Math.Min((int)y, cells - 1);
        double u = x - i;
        double v = y - j;
        var (gx, gy) = gradients[j, i];
        double corner00 = gx * u + gy * v;
        (gx, gy) = gradients[j, i + 1];
        double corner10 = gx * (u - 1.0) + gy * v;
        (gx, gy) = gradients[j + 1, i];
        double corner01 = gx * u + gy * (v - 1.0);
        (gx, gy) = gradients[j + 1, i + 1];
        double corner11 = gx * (u - 1.0) + gy * (v - 1.0);
        double fu = Fade(u);
        double fv = Fade(v);
        double bottom = corner00 + fu * (corner10 - corner00);
        double top = corner01 + fu * (corner11 - corner01);
        return bottom + fv * (top - bottom);
    }

    /// <summary>
    /// Sample the sum of the octaves <paramref name="samples"/> times per cell. Octave k has 2^k times as many cells and
    /// half the amplitude of octave k - 1. Returns the samples.
    /// </summary>
    public static List<double> Perlin1D(TracedPlane plane, TracedPlot? chart, List<double[]> octaves, int samples, bool smooth)
    {
        double[] gradients = octaves[0];
        int cells = gradients.Length - 1;
        for (int i = 0; i <= cells; i++)
        {
            plane.Path($"gradient {i}", [(i - 0.25, -0.25 * gradients[i]), (i + 0.25, 0.25 * gradients[i])], state: "visited");
        }
        var values = new List<double>();
        for (int s = 0; s <= cells * samples; s++)
        {
            double x = (double)s / samples;
            if (s % samples == 0 && s < cells * samples)
            {
                int i = s / samples; // a new cell: show the two lines the noise blends across it
                plane.Path("left line", [(i, 0.0), (i + 1.0, gradients[i])], state: "frontier");
                plane.Path("right line", [(i, -gradients[i + 1]), (i + 1.0, 0.0)], state: "pivot");
            }
            double total = 0.0;
            double amplitude = 1.0;
            double frequency = 1.0;
            for (int k = 0; k < octaves.Count; k++)
            {
                double value = amplitude * Noise1D(octaves[k], x * frequency, smooth);
                chart?.Add($"octave {k + 1}", x, value);
                total += value;
                amplitude *= 0.5;
                frequency *= 2.0;
            }
            plane.Extend("noise", x, total);
            values.Add(total);
        }
        plane.Path("left line", []);
        plane.Path("right line", []);
        return values;
    }

    /// <summary>
    /// Fill the table with the noise at the centres of <paramref name="samples"/> by <paramref name="samples"/> squares
    /// in every cell, then colour the whole plane.
    /// </summary>
    public static void Perlin2D(TracedPlane plane, TracedGrid table, (double X, double Y)[,] gradients, int samples)
    {
        int cells = gradients.GetLength(0) - 1;
        for (int j = 0; j <= cells; j++)
        {
            for (int i = 0; i <= cells; i++)
            {
                var (gx, gy) = gradients[j, i];
                plane.Add(i, j);
                plane.Path($"gradient {i},{j}", [(i, j), (i + 0.4 * gx, j + 0.4 * gy)], state: "visited");
            }
        }
        int n = cells * samples;
        int probe = plane.Add(0.0, 0.0, "sample", "diamond");
        for (int r = 0; r < n; r++)
        {
            double y = (double)(2 * (n - 1 - r) + 1) / (2 * samples); // the table's top row is the top of the plane
            for (int c = 0; c < n; c++)
            {
                double x = (double)(2 * c + 1) / (2 * samples);
                plane.Move(probe, x, y);
                table.SetReal(r, c, Noise2D(gradients, x, y));
            }
        }
        plane.Remove(probe);
        plane.SetField(4 * cells + 1, 4 * cells + 1, (x, y) => Noise2D(gradients, x, y));
    }

    /// <summary>k / samples written out, 5 / 2 as "2.5" and 4 / 2 as "2". <paramref name="samples"/> must divide 100.</summary>
    private static string Label(int k, int samples)
    {
        int whole = k / samples;
        int hundredths = k % samples * 100 / samples;
        if (hundredths == 0)
        {
            return whole.ToString();
        }
        return $"{whole}.{hundredths / 10}{hundredths % 10}".TrimEnd('0');
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Gradient");
        t.Legend("frontier", "Line of the left gradient");
        t.Legend("pivot", "Line of the right gradient");
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        int cells = input.GetProperty("cells").GetInt32();
        int samples = input.GetProperty("samples").GetInt32();
        if (input.GetProperty("dimensions").GetInt32() == 1)
        {
            TracedPlane plane = t.Plane("noise", JsonSerializer.SerializeToElement(
                new { x_min = 0, x_max = cells, y_min = -1, y_max = 1, x_label = "x", y_label = "noise" }));
            int count = input.GetProperty("octaves").GetInt32();
            var octaves = new List<double[]>();
            for (int k = 0; k < count; k++)
            {
                var gradients = new double[(cells << k) + 1];
                for (int i = 0; i < gradients.Length; i++)
                {
                    gradients[i] = 2.0 * prng.NextDouble() - 1.0;
                }
                octaves.Add(gradients);
            }
            TracedPlot? chart = count > 1
                ? t.Plot("octaves", Enumerable.Range(1, count).Select(k => $"octave {k}"), "x", "noise")
                : null;
            Perlin1D(plane, chart, octaves, samples, input.GetProperty("smooth").GetBoolean());
        }
        else
        {
            TracedPlane plane = t.Plane("noise", JsonSerializer.SerializeToElement(
                new { x_min = 0, x_max = cells, y_min = 0, y_max = cells }));
            var gradients = new (double X, double Y)[cells + 1, cells + 1];
            for (int j = 0; j <= cells; j++)
            {
                for (int i = 0; i <= cells; i++)
                {
                    double angle = Tau * prng.NextDouble();
                    gradients[j, i] = (Fmath.Cos(angle), Fmath.Sin(angle));
                }
            }
            int n = cells * samples;
            var rows = Enumerable.Range(0, n).Select(r => Label(2 * (n - 1 - r) + 1, 2 * samples)).ToList();
            var cols = Enumerable.Range(0, n).Select(c => Label(2 * c + 1, 2 * samples)).ToList();
            TracedGrid table = t.Table("samples", rows, cols);
            Perlin2D(plane, table, gradients, samples);
        }
    }
}
