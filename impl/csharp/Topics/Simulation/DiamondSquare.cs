// The diamond-square algorithm: a random landscape on a (2^k + 1) by (2^k + 1) grid of heights, coarse to fine.
//
// Start with the four corners. Then, while the squares are bigger than one cell, halve them in two steps. The
// diamond step sets the middle of every square to the average of its four corners plus a random offset. The square
// step sets the middle of every edge to the average of the points above, right, below and left of it (three on the
// border of the grid) plus a random offset. Every pass the offsets shrink by the roughness factor, so big hills come
// first and small bumps last.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class DiamondSquare
{
    private static readonly (int Dr, int Dc)[] Around = [(-1, 0), (0, 1), (1, 0), (0, -1)]; // above, right, below, left

    /// <summary>A random number between -amplitude and amplitude.</summary>
    private static double Offset(double amplitude, Prng prng) => (2.0 * prng.NextDouble() - 1.0) * amplitude;

    /// <summary>The middle of every step-by-step square: the average of its corners plus an offset.</summary>
    private static void DiamondStep(TracedGrid heights, double[,] h, int step, double amplitude, Prng prng)
    {
        int n = h.GetLength(0);
        int half = step / 2;
        for (int r = half; r < n; r += step)
        {
            for (int c = half; c < n; c += step)
            {
                double average = (h[r - half, c - half] + h[r - half, c + half] + h[r + half, c + half]
                                  + h[r + half, c - half]) / 4.0;
                h[r, c] = average + Offset(amplitude, prng);
                heights.SetReal(r, c, h[r, c]);
                heights.Mark(r, c, "frontier");
            }
        }
    }

    /// <summary>The middle of every edge: the average of the points half a step away that exist, plus an offset.</summary>
    private static void SquareStep(TracedGrid heights, double[,] h, int step, double amplitude, Prng prng)
    {
        int n = h.GetLength(0);
        int half = step / 2;
        for (int r = 0; r < n; r += half)
        {
            for (int c = (r + half) % step; c < n; c += step)
            {
                double total = 0.0;
                int count = 0;
                foreach (var (dr, dc) in Around)
                {
                    int nr = r + dr * half, nc = c + dc * half;
                    if (nr >= 0 && nr < n && nc >= 0 && nc < n)
                    {
                        total += h[nr, nc];
                        count++;
                    }
                }
                h[r, c] = total / count + Offset(amplitude, prng);
                heights.SetReal(r, c, h[r, c]);
            }
        }
    }

    /// <summary>
    /// Draw the heights known so far, every <paramref name="step"/>th row and column, as a landscape. Row 0 of the
    /// grid is the far edge of the plane.
    /// </summary>
    private static void ShowLandscape(TracedPlane plane, double[,] h, int step)
    {
        int n = h.GetLength(0);
        int points = (n - 1) / step + 1;
        plane.SetField(points, points, (x, y) => h[n - 1 - (int)y, (int)x], true);
    }

    /// <summary>Fill in every height, pass by pass.</summary>
    public static void Generate(TracedGrid heights, TracedPlane plane, Tracer t, double[,] h, double amplitude,
                                double roughness, Prng prng)
    {
        int n = h.GetLength(0);
        int step = n - 1;
        ShowLandscape(plane, h, step);
        while (step > 1)
        {
            t.Set("step", step);
            t.Set("offsets up to", amplitude);
            DiamondStep(heights, h, step, amplitude, prng);
            SquareStep(heights, h, step, amplitude, prng);
            step /= 2;
            amplitude *= roughness;
            ShowLandscape(plane, h, step);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Corner");
        t.Legend("frontier", "Set by a diamond step");
        int n = input.GetProperty("size").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var labels = Enumerable.Range(0, n).Select(k => k.ToString()).ToList();
        TracedGrid heights = t.Table("heights", labels, labels);
        TracedPlane plane = t.Plane("landscape", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = n - 1, y_min = 0, y_max = n - 1 }));
        var h = new double[n, n];
        (int R, int C)[] corners = [(0, 0), (0, n - 1), (n - 1, n - 1), (n - 1, 0)];
        JsonElement heightsGiven = input.GetProperty("corners");
        for (int k = 0; k < 4; k++)
        {
            var (r, c) = corners[k];
            h[r, c] = heightsGiven[k].GetDouble();
            heights.SetReal(r, c, h[r, c]);
            heights.Mark(r, c, "done");
        }
        double roughness = input.GetProperty("roughness").GetDouble();
        t.Set("roughness", roughness);
        Generate(heights, plane, t, h, input.GetProperty("amplitude").GetDouble(), roughness, prng);
    }
}
