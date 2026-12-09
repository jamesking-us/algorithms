// Andrew's monotone chain: the convex hull from points sorted by x, as a lower and an upper chain.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class MonotoneChain
{
    /// <summary>Point names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>
    /// Twice the signed area of the triangle o, a, b. Positive when the walk o -> a -> b turns left
    /// (counter-clockwise), negative when it turns right, zero when the three points lie on one line.
    /// </summary>
    public static double Cross(TracedPlane plane, int o, int a, int b)
    {
        double ax = plane.X(a) - plane.X(o);
        double ay = plane.Y(a) - plane.Y(o);
        double bx = plane.X(b) - plane.X(o);
        double by = plane.Y(b) - plane.Y(o);
        return ax * by - ay * bx;
    }

    /// <summary>The turn test: does the walk a -> b -> c turn left at b?</summary>
    private static bool TurnsLeft(TracedPlane plane, Tracer t, int a, int b, int c)
    {
        plane.Pair(b, c);
        double turn = Cross(plane, a, b, c);
        t.Set("turn", turn > 0 ? "left" : turn < 0 ? "right" : "straight");
        return turn > 0;
    }

    /// <summary>Where the points are, for drawing a line through them.</summary>
    private static IEnumerable<(double X, double Y)> Corners(TracedPlane plane, IEnumerable<int> points) =>
        points.Select(p => (plane.X(p), plane.Y(p))).ToList();

    /// <summary>
    /// Walk the points in the given order, keeping only left turns: one half of the hull.
    /// A point popped here is ruled out, unless it is in <paramref name="kept"/>, the half found before.
    /// </summary>
    private static List<int> Chain(TracedPlane plane, Tracer t, IEnumerable<int> order, string label, List<int> kept)
    {
        var hull = new List<int>(); // a stack: the last element is the top
        foreach (int p in order)
        {
            // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
            while (hull.Count >= 2 && !TurnsLeft(plane, t, hull[^2], hull[^1], p))
            {
                if (!kept.Contains(hull[^1]))
                {
                    plane.Mark(hull[^1], "rejected");
                }
                hull.RemoveAt(hull.Count - 1);
                plane.Path(label, Corners(plane, hull), state: "active");
            }
            hull.Add(p);
            if (hull.Count == 1)
            {
                plane.Path(label, Corners(plane, hull), state: "active");
            }
            else
            {
                plane.Extend(label, plane.X(p), plane.Y(p));
            }
        }
        plane.Path(label, Corners(plane, hull), state: "done");
        return hull;
    }

    /// <summary>Return the corners of the convex hull, counter-clockwise from the leftmost point. The points must be distinct.</summary>
    public static List<int> ConvexHull(TracedPlane plane, Tracer t, IReadOnlyList<int> points)
    {
        // Left to right, and bottom to top where x is the same. Every point has its own place.
        List<int> order = points.OrderBy(p => plane.X(p)).ThenBy(p => plane.Y(p)).ThenBy(p => p).ToList();
        plane.Path("sorted order", Corners(plane, order));
        List<int> hull;
        if (order.Count <= 1)
        {
            hull = order;
        }
        else
        {
            // The lower hull, left to right; then the upper hull, right to left.
            List<int> lower = Chain(plane, t, order, "lower hull", []);
            plane.MarkAll(lower, "done");
            // Points ruled out below may still be corners of the upper hull.
            List<int> leftOut = order.Where(p => !lower.Contains(p)).ToList();
            if (leftOut.Count > 0)
            {
                plane.MarkAll(leftOut, "idle");
            }
            List<int> upper = Chain(plane, t, Enumerable.Reverse(order), "upper hull", lower);
            plane.MarkAll(upper, "done");
            // Each chain ends where the other starts: drop the repeats.
            hull = [.. lower[..^1], .. upper[..^1]];
            plane.Path("lower hull", []);
            plane.Path("upper hull", []);
        }
        plane.Path("sorted order", []);
        plane.Path("hull", Corners(plane, hull), closed: true, state: "done");
        t.Set("corners", hull.Count);
        return hull;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var points = new List<int>();
        foreach (JsonElement point in input.GetProperty("points").EnumerateArray())
        {
            points.Add(plane.Add(point[0].GetDouble(), point[1].GetDouble(), Name(points.Count)));
        }
        ConvexHull(plane, t, points);
    }
}
