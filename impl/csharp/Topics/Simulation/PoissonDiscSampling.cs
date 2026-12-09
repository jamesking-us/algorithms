// Poisson-disc sampling (Bridson's algorithm): random points, no two closer than r, packed until no more fit.
//
// An active list holds the points that may still have room around them. Repeatedly pick one at random and throw
// up to k candidates into the ring between r and 2r around it. A candidate is kept if no point lies within r of
// it; then it becomes active too. If all k candidates fail, the point is retired. A background grid of cells of
// side r / sqrt(2) holds at most one point per cell, so checking a candidate means looking at the 5 by 5 cells
// around it, not at every point.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class PoissonDiscSampling
{
    private const double Tau = 6.283185307179586;
    private const double Sqrt2 = 1.4142135623730951;

    /// <summary>Twenty-four points round a circle.</summary>
    private static List<(double X, double Y)> Ring(double x, double y, double radius) =>
        Enumerable.Range(0, 24)
            .Select(k => (x + radius * Fmath.Cos(Tau * k / 24), y + radius * Fmath.Sin(Tau * k / 24)))
            .ToList();

    private sealed class Sampler(TracedPlane plane, TracedGrid background, double radius, double cell)
    {
        private readonly int[,] _owner = NewOwner(background.Rows, background.Cols); // [j, i]: the point in a cell

        private static int[,] NewOwner(int rows, int cols)
        {
            var owner = new int[rows, cols];
            for (int j = 0; j < rows; j++)
            {
                for (int i = 0; i < cols; i++)
                {
                    owner[j, i] = -1;
                }
            }
            return owner;
        }

        /// <summary>The background cell (column i, row j counted from the bottom) that holds the position.</summary>
        private (int I, int J) CellOf(double x, double y) =>
            ((int)((x - plane.XMin) / cell), (int)((y - plane.YMin) / cell));

        /// <summary>A point closer than r to (x, y), or -1. Only the 5 by 5 cells around its cell can hold one.</summary>
        public int Conflict(double x, double y)
        {
            var (i, j) = CellOf(x, y);
            for (int jj = Math.Max(j - 2, 0); jj < Math.Min(j + 3, _owner.GetLength(0)); jj++)
            {
                for (int ii = Math.Max(i - 2, 0); ii < Math.Min(i + 3, _owner.GetLength(1)); ii++)
                {
                    int q = _owner[jj, ii];
                    if (q >= 0)
                    {
                        double dx = plane.X(q) - x;
                        double dy = plane.Y(q) - y;
                        if (dx * dx + dy * dy < radius * radius)
                        {
                            return q;
                        }
                    }
                }
            }
            return -1;
        }

        /// <summary>Add a point, record it in its background cell and make it active.</summary>
        public int Keep(double x, double y)
        {
            int p = plane.Add(x, y);
            var (i, j) = CellOf(x, y);
            _owner[j, i] = p;
            background.Set(background.Rows - 1 - j, i, p); // the grid's top row is the top of the plane
            plane.Mark(p, "frontier");
            return p;
        }
    }

    /// <summary>Bridson's algorithm. Returns the points, in the order they were kept.</summary>
    public static List<int> PoissonDisc(TracedPlane plane, TracedGrid background, Tracer t, double radius, int tries,
                                        Prng prng)
    {
        var sampler = new Sampler(plane, background, radius, radius / Sqrt2);
        double width = plane.XMax - plane.XMin;
        double height = plane.YMax - plane.YMin;
        double x = plane.XMin + prng.NextDouble() * width;
        double y = plane.YMin + prng.NextDouble() * height;
        var points = new List<int> { sampler.Keep(x, y) };
        var active = new List<int> { points[0] };
        t.Set("active", active.Count);
        while (active.Count > 0)
        {
            int k = prng.NextInt(active.Count);
            int p = active[k];
            plane.Mark(p, "active");
            plane.Path("inner", Ring(plane.X(p), plane.Y(p), radius), closed: true, state: "active");
            plane.Path("outer", Ring(plane.X(p), plane.Y(p), 2.0 * radius), closed: true, state: "active");
            bool found = false;
            var thrown = new List<int>(); // candidates that failed, removed together at the end of the round
            for (int attempt = 0; attempt < tries; attempt++)
            {
                double angle = Tau * prng.NextDouble();
                double distance = radius * (1.0 + prng.NextDouble());
                x = plane.X(p) + distance * Fmath.Cos(angle);
                y = plane.Y(p) + distance * Fmath.Sin(angle);
                if (!(plane.XMin <= x && x < plane.XMax && plane.YMin <= y && y < plane.YMax))
                {
                    continue; // outside the plane: a wasted try
                }
                int q = sampler.Conflict(x, y);
                if (q < 0)
                {
                    points.Add(sampler.Keep(x, y));
                    active.Add(points[^1]);
                    found = true;
                    break;
                }
                int candidate = plane.Add(x, y);
                plane.Pair(candidate, q); // too close to q
                thrown.Add(candidate);
            }
            if (thrown.Count > 0)
            {
                plane.RemoveAll(thrown);
            }
            if (found)
            {
                plane.Mark(p, "frontier");
            }
            else
            {
                active[k] = active[^1]; // no room around p: retire it
                active.RemoveAt(active.Count - 1);
                plane.Mark(p, "done");
            }
            t.Set("active", active.Count);
            t.Set("points", points.Count);
        }
        plane.Path("inner", []);
        plane.Path("outer", []);
        return points;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Active");
        t.Legend("active", "Throwing around this point");
        t.Legend("done", "Retired: no room left");
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        double radius = input.GetProperty("radius").GetDouble();
        int tries = input.GetProperty("tries").GetInt32();
        double cell = radius / Sqrt2;
        int cols = (int)((plane.XMax - plane.XMin) / cell) + 1;
        int rows = (int)((plane.YMax - plane.YMin) / cell) + 1;
        TracedGrid background = t.Grid("background", JsonSerializer.SerializeToElement(
            new { cells = Enumerable.Repeat(new string('.', cols), rows).ToArray() }));
        t.Set("r", radius);
        t.Set("k", tries);
        PoissonDisc(plane, background, t, radius, tries, new Prng(input.GetProperty("seed").GetUInt64()));
    }
}
