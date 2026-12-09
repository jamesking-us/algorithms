// Closest pair of points by divide and conquer: split with a line, solve each side, check a strip.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

/// <summary>
/// Finds the two points of a plane that are nearest to each other.
///
/// The points are numbered from left to right, so points lo..hi are a vertical slab of the plane.
/// Distances are kept squared: the smaller of two squares belongs to the smaller of two distances,
/// so no square root is needed to compare them.
/// </summary>
public sealed class ClosestPair(TracedPlane plane, Tracer t)
{
    /// <summary>The smallest squared distance measured so far.</summary>
    public double Best { get; private set; } = double.PositiveInfinity;

    /// <summary>The two points that are that far apart.</summary>
    public (int A, int B) Pair { get; private set; } = (-1, -1);

    /// <summary>
    /// A square root by Newton's iteration, used only to draw the strip at its true width. The search
    /// itself never needs one. It is written out, with a fixed number of steps, so that all four
    /// languages of this site compute exactly the same number.
    /// </summary>
    public static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 40; step++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /// <summary>Merge two lists of points that are each in order of y, as merge sort does.</summary>
    private List<int> MergeByY(List<int> low, List<int> high)
    {
        var merged = new List<int>();
        int i = 0;
        int j = 0;
        while (i < low.Count && j < high.Count)
        {
            if (plane.Y(high[j]) < plane.Y(low[i]))
            {
                merged.Add(high[j++]);
            }
            else
            {
                merged.Add(low[i++]);
            }
        }
        merged.AddRange(low.Skip(i));
        merged.AddRange(high.Skip(j));
        return merged;
    }

    /// <summary>Measure one pair, and remember it if it is the closest so far.</summary>
    private void Measure(int a, int b)
    {
        plane.Pair(a, b);
        double dx = plane.X(b) - plane.X(a);
        double dy = plane.Y(b) - plane.Y(a);
        double squared = dx * dx + dy * dy;
        if (squared < Best)
        {
            Best = squared;
            Pair = (a, b);
            plane.Path("closest pair", [(plane.X(a), plane.Y(a)), (plane.X(b), plane.Y(b))], state: "path");
            t.Set("best squared distance", squared);
        }
    }

    /// <summary>Show the vertical line that divides the slab being solved.</summary>
    private void DrawLine(double x) =>
        plane.Path("dividing line", [(x, plane.YMin), (x, plane.YMax)], state: "pivot");

    /// <summary>Show the strip around the dividing line as a box from the bottom of the plane to the top.</summary>
    private void DrawStrip(double west, double east)
    {
        double low = plane.YMin;
        double high = plane.YMax;
        plane.Path("strip", [(west, low), (east, low), (east, high), (west, high)], closed: true, state: "frontier");
    }

    /// <summary>Find the closest pair among points lo..hi. Return those points in order of y.</summary>
    public List<int> Solve(int lo, int hi)
    {
        t.Enter("closest", [("lo", lo), ("hi", hi)]);
        List<int> byY;
        if (hi - lo < 3)
        {
            // Two or three points: measure every pair.
            for (int a = lo; a <= hi; a++)
            {
                for (int b = a + 1; b <= hi; b++)
                {
                    Measure(a, b);
                }
            }
            byY = Enumerable.Range(lo, hi - lo + 1).OrderBy(p => plane.Y(p)).ThenBy(p => p).ToList();
            t.Exit();
            return byY;
        }

        // Divide: a vertical line between the two middle points.
        int mid = (lo + hi) / 2;
        double line = (plane.X(mid) + plane.X(mid + 1)) / 2.0;
        DrawLine(line);
        List<int> left = Solve(lo, mid);
        List<int> right = Solve(mid + 1, hi);
        byY = MergeByY(left, right);

        // Combine: a closer pair with one point on each side lies within the best distance of the line.
        DrawLine(line);
        double reach = SquareRoot(Best);
        DrawStrip(Math.Max(line - reach, plane.X(lo)), Math.Min(line + reach, plane.X(hi)));
        List<int> strip = byY.Where(p => (plane.X(p) - line) * (plane.X(p) - line) < Best).ToList();
        if (strip.Count >= 2)
        {
            plane.MarkAll(strip, "active");
            for (int i = 0; i < strip.Count; i++)
            {
                // Going up the strip, stop at the first point too far above: the rest are farther still.
                for (int j = i + 1; j < strip.Count; j++)
                {
                    double rise = plane.Y(strip[j]) - plane.Y(strip[i]);
                    if (rise * rise >= Best)
                    {
                        break;
                    }
                    Measure(strip[i], strip[j]);
                }
            }
            plane.MarkAll(strip, "idle");
        }
        t.Exit();
        return byY;
    }
}

public static class ClosestPairOfPoints
{
    /// <summary>Return the closest two of the points 0..count-1, which must be numbered from left to right.</summary>
    public static (int A, int B) Find(TracedPlane plane, Tracer t, int count)
    {
        var search = new ClosestPair(plane, t);
        if (count >= 2)
        {
            search.Solve(0, count - 1);
            plane.Path("dividing line", []);
            plane.Path("strip", []);
            plane.Mark(search.Pair.A, "path");
            plane.Mark(search.Pair.B, "path");
        }
        return search.Pair;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        // Sort by x first (by y where x is equal), so that a range of point numbers is a vertical slab.
        List<(double X, double Y)> points = input.GetProperty("points").EnumerateArray()
            .Select(point => (X: point[0].GetDouble(), Y: point[1].GetDouble()))
            .OrderBy(point => point.X).ThenBy(point => point.Y)
            .ToList();
        for (int i = 0; i < points.Count; i++)
        {
            plane.Add(points[i].X, points[i].Y, i.ToString());
        }
        t.Note("Points are numbered left to right. Distances are compared squared, so no square root is needed");
        Find(plane, t, points.Count);
    }
}
