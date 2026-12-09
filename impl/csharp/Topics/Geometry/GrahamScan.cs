// Graham scan: the convex hull of a set of points, by sorting them around a pivot and scanning.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class GrahamScan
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

    /// <summary>The squared distance between two points: enough to tell which of two is nearer.</summary>
    public static double Distance2(TracedPlane plane, int a, int b)
    {
        double dx = plane.X(b) - plane.X(a);
        double dy = plane.Y(b) - plane.Y(a);
        return dx * dx + dy * dy;
    }

    /// <summary>The lowest point, and the leftmost of those if several are equally low. It is always a corner.</summary>
    public static int Lowest(TracedPlane plane, IReadOnlyList<int> points)
    {
        int best = points[0];
        foreach (int p in points)
        {
            if (plane.Y(p) < plane.Y(best) || (plane.Y(p) == plane.Y(best) && plane.X(p) < plane.X(best)))
            {
                best = p;
            }
        }
        return best;
    }

    /// <summary>
    /// Order two points by the direction in which the pivot sees them, counter-clockwise: negative when
    /// a comes first. No angle is computed: a comes first exactly when pivot -> a -> b turns left.
    /// </summary>
    public static int ByAngle(TracedPlane plane, int pivot, int a, int b)
    {
        double turn = Cross(plane, pivot, a, b);
        if (turn != 0)
        {
            return turn > 0 ? -1 : 1;
        }
        // The same direction: the nearer one first, so that the scan meets the farther one later.
        double near = Distance2(plane, pivot, a);
        double far = Distance2(plane, pivot, b);
        if (near != far)
        {
            return near < far ? -1 : 1;
        }
        return a - b;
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
        points.Select(p => (plane.X(p), plane.Y(p)));

    /// <summary>Return the corners of the convex hull, counter-clockwise from the lowest point.</summary>
    public static List<int> ConvexHull(TracedPlane plane, Tracer t, IReadOnlyList<int> points)
    {
        int pivot = Lowest(plane, points);
        plane.Mark(pivot, "pivot");
        var order = new List<int> { pivot };
        order.AddRange(points.Where(p => p != pivot));
        order.Sort(1, order.Count - 1, Comparer<int>.Create((a, b) => ByAngle(plane, pivot, a, b)));
        plane.Path("sorted order", Corners(plane, order), closed: true);

        var hull = new List<int> { pivot }; // a stack: the last element is the top
        plane.Path("hull", Corners(plane, hull), state: "active");
        foreach (int p in order.Skip(1))
        {
            // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
            while (hull.Count >= 2 && !TurnsLeft(plane, t, hull[^2], hull[^1], p))
            {
                plane.Mark(hull[^1], "rejected");
                hull.RemoveAt(hull.Count - 1);
                plane.Path("hull", Corners(plane, hull), state: "active");
            }
            hull.Add(p);
            plane.Extend("hull", plane.X(p), plane.Y(p));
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
