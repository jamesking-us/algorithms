// Quickhull: the convex hull by divide and conquer, splitting at the point farthest from a line.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

/// <summary>Builds the hull as a counter-clockwise list of corners, inserting each new corner where it belongs.</summary>
public sealed class Quickhull(TracedPlane plane, Tracer t)
{
    public List<int> Hull { get; } = [];
    public int Discarded { get; set; }

    /// <summary>Point names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>
    /// Twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line
    /// from o through a, negative when it lies to the right, zero when the three points lie on one line.
    /// </summary>
    public static double Cross(TracedPlane plane, int o, int a, int b)
    {
        double ax = plane.X(a) - plane.X(o);
        double ay = plane.Y(a) - plane.Y(o);
        double bx = plane.X(b) - plane.X(o);
        double by = plane.Y(b) - plane.Y(o);
        return ax * by - ay * bx;
    }

    /// <summary>How far r lies in the direction from p to q, times the length of pq: a dot product.</summary>
    private static double Along(TracedPlane plane, int p, int q, int r) =>
        (plane.X(r) - plane.X(p)) * (plane.X(q) - plane.X(p)) + (plane.Y(r) - plane.Y(p)) * (plane.Y(q) - plane.Y(p));

    /// <summary>The points strictly to the right of the line from p to q.</summary>
    private static List<int> RightOf(TracedPlane plane, int p, int q, IEnumerable<int> points) =>
        points.Where(r => Cross(plane, p, q, r) < 0).ToList();

    /// <summary>Where the points are, for drawing a line through them.</summary>
    private static List<(double X, double Y)> Corners(TracedPlane plane, IEnumerable<int> points) =>
        points.Select(p => (plane.X(p), plane.Y(p))).ToList();

    /// <summary>Find the corners between p and q. <paramref name="outside"/> holds the points right of p -> q, beyond the hull so far.</summary>
    public void Find(int p, int q, List<int> outside)
    {
        if (outside.Count == 0)
        {
            return; // p -> q is an edge of the hull
        }
        t.Enter("find", [("p", Name(p)), ("q", Name(q))]);
        plane.Path("dividing line", Corners(plane, [p, q]), state: "pivot");
        // The point farthest from the line. The cross product is its distance times |pq|, so no
        // square root is needed. On a tie, the one nearer p: a corner, not a point between two.
        int far = outside[0];
        foreach (int r in outside.Skip(1))
        {
            plane.Pair(far, r);
            double gain = Cross(plane, q, p, r) - Cross(plane, q, p, far);
            if (gain > 0 || (gain == 0 && Along(plane, p, q, r) < Along(plane, p, q, far)))
            {
                far = r;
            }
        }
        plane.Mark(far, "done");
        Hull.Insert(Hull.IndexOf(p) + 1, far);
        plane.Path("hull", Corners(plane, Hull), closed: true, state: "active");

        // Nothing inside the triangle p, far, q can be a corner. Everything else lies beyond one
        // of its two outer sides, and is searched from that side.
        plane.Path("triangle", Corners(plane, [p, far, q]), closed: true, state: "frontier");
        List<int> first = RightOf(plane, p, far, outside);
        List<int> second = RightOf(plane, far, q, outside);
        List<int> inside = outside.Where(r => r != far && !first.Contains(r) && !second.Contains(r)).ToList();
        if (inside.Count > 0)
        {
            plane.MarkAll(inside, "rejected");
            Discarded += inside.Count;
            t.Set("discarded", Discarded);
        }
        plane.Path("triangle", []);
        Find(p, far, first);
        Find(far, q, second);
        t.Exit();
    }

    /// <summary>Return the corners of the convex hull, counter-clockwise from the leftmost point. The points must be distinct.</summary>
    public static List<int> ConvexHull(TracedPlane plane, Tracer t, IReadOnlyList<int> points)
    {
        // The leftmost and the rightmost point (the lowest and the highest on a tie) are corners.
        int a = points[0];
        int b = points[0];
        foreach (int p in points)
        {
            if (plane.X(p) < plane.X(a) || (plane.X(p) == plane.X(a) && plane.Y(p) < plane.Y(a)))
            {
                a = p;
            }
            if (plane.X(p) > plane.X(b) || (plane.X(p) == plane.X(b) && plane.Y(p) > plane.Y(b)))
            {
                b = p;
            }
        }
        var search = new Quickhull(plane, t);
        search.Hull.Add(a);
        plane.Mark(a, "done");
        if (b != a)
        {
            search.Hull.Add(b);
            plane.Mark(b, "done");
            plane.Path("hull", Corners(plane, search.Hull), closed: true, state: "active");
            // The line from a to b splits the rest: below it, then above it on the way back.
            List<int> below = RightOf(plane, a, b, points);
            List<int> above = RightOf(plane, b, a, points);
            List<int> between = points.Where(r => r != a && r != b && !below.Contains(r) && !above.Contains(r)).ToList();
            if (between.Count > 0)
            {
                plane.MarkAll(between, "rejected"); // on the line itself, between two corners
                search.Discarded = between.Count;
                t.Set("discarded", search.Discarded);
            }
            search.Find(a, b, below);
            search.Find(b, a, above);
            plane.Path("dividing line", []);
        }
        plane.Path("hull", Corners(plane, search.Hull), closed: true, state: "done");
        t.Set("corners", search.Hull.Count);
        return search.Hull;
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
