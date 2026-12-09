// Jarvis march (gift wrapping): the convex hull of a set of points, found one corner at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class JarvisMarch
{
    /// <summary>Point names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>
    /// Twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line from
    /// o through a, negative when it lies to the right, zero when the three points lie on one line.
    /// </summary>
    public static double Cross(TracedPlane plane, int o, int a, int b)
    {
        double ax = plane.X(a) - plane.X(o);
        double ay = plane.Y(a) - plane.Y(o);
        double bx = plane.X(b) - plane.X(o);
        double by = plane.Y(b) - plane.Y(o);
        return ax * by - ay * bx;
    }

    /// <summary>The squared distance between two points: enough to tell which of two is farther.</summary>
    public static double Distance2(TracedPlane plane, int a, int b)
    {
        double dx = plane.X(b) - plane.X(a);
        double dy = plane.Y(b) - plane.Y(a);
        return dx * dx + dy * dy;
    }

    /// <summary>The leftmost point, and the lowest of those if several are equally far left. It is always a corner.</summary>
    public static int Leftmost(TracedPlane plane, IReadOnlyList<int> points)
    {
        int best = points[0];
        foreach (int p in points)
        {
            if (plane.X(p) < plane.X(best) || (plane.X(p) == plane.X(best) && plane.Y(p) < plane.Y(best)))
            {
                best = p;
            }
        }
        return best;
    }

    /// <summary>The two ends of the segment from a to b, for drawing it.</summary>
    private static (double X, double Y)[] Edge(TracedPlane plane, int a, int b) =>
        [(plane.X(a), plane.Y(a)), (plane.X(b), plane.Y(b))];

    /// <summary>
    /// Return the corners of the convex hull, counter-clockwise from the leftmost point.
    /// The points must be distinct.
    /// </summary>
    public static List<int> ConvexHull(TracedPlane plane, Tracer t, IReadOnlyList<int> points)
    {
        int start = Leftmost(plane, points);
        var hull = new List<int> { start };
        plane.Mark(start, "done");
        plane.Path("hull", [(plane.X(start), plane.Y(start))], state: "done");
        int tests = 0;
        int current = start;
        while (points.Count > 1)
        {
            // Guess any other point, then let every point to the right of the guessed edge replace the guess.
            int candidate = points[0] != current ? points[0] : points[1];
            plane.Path("candidate edge", Edge(plane, current, candidate), state: "active");
            foreach (int q in points)
            {
                if (q == current || q == candidate)
                {
                    continue;
                }
                plane.Pair(candidate, q);
                double turn = Cross(plane, current, candidate, q);
                tests++;
                // On the same line the farther point wins: the nearer one is on the edge, not a corner.
                bool farther = Distance2(plane, current, q) > Distance2(plane, current, candidate);
                if (turn < 0 || (turn == 0 && farther))
                {
                    candidate = q;
                    plane.Path("candidate edge", Edge(plane, current, candidate), state: "active");
                }
            }
            // Nothing lies to the right of this edge, so it is an edge of the hull.
            t.Set("turn tests", tests);
            plane.Extend("hull", plane.X(candidate), plane.Y(candidate));
            if (candidate == start)
            {
                break; // wrapped all the way round
            }
            hull.Add(candidate);
            plane.Mark(candidate, "done");
            current = candidate;
        }
        plane.Path("candidate edge", []);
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
