// Rotating calipers: the diameter of a convex polygon, from its antipodal pairs of corners.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

/// <summary>Finds the two corners of a convex polygon that are farthest apart.</summary>
public sealed class RotatingCalipers(TracedPlane plane, Tracer t)
{
    private const double Reach = 64; // how many edge lengths a caliper line runs each way: far past the picture

    private double _best = -1; // the largest squared distance measured so far
    private (int A, int B) _pair = (-1, -1);
    private int _measured;

    /// <summary>Point names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>
    /// Twice the signed area of the triangle o, a, b: positive when b is left of the line o -> a.
    /// For a fixed o and a it grows with b's distance from that line, so it compares distances
    /// without a square root.
    /// </summary>
    private double Cross(int o, int a, int b)
    {
        double ax = plane.X(a) - plane.X(o);
        double ay = plane.Y(a) - plane.Y(o);
        double bx = plane.X(b) - plane.X(o);
        double by = plane.Y(b) - plane.Y(o);
        return ax * by - ay * bx;
    }

    /// <summary>The squared distance between two points: enough to tell which of two is farther.</summary>
    private double Distance2(int a, int b)
    {
        double dx = plane.X(b) - plane.X(a);
        double dy = plane.Y(b) - plane.Y(a);
        return dx * dx + dy * dy;
    }

    /// <summary>Measure one antipodal pair, and remember it if it is the farthest so far.</summary>
    private void Measure(int a, int b)
    {
        plane.Pair(a, b);
        double squared = Distance2(a, b);
        _measured++;
        t.Set("pairs measured", _measured);
        if (squared > _best)
        {
            _best = squared;
            _pair = (a, b);
            plane.Path("farthest pair", [(plane.X(a), plane.Y(a)), (plane.X(b), plane.Y(b))], state: "path");
            t.Set("best d²", squared);
        }
    }

    /// <summary>Draw a line through point <paramref name="through"/>, parallel to the edge from i to j.</summary>
    private void Caliper(string label, int through, int i, int j)
    {
        double dx = plane.X(j) - plane.X(i);
        double dy = plane.Y(j) - plane.Y(i);
        double x = plane.X(through);
        double y = plane.Y(through);
        plane.Path(label, [(x - Reach * dx, y - Reach * dy), (x + Reach * dx, y + Reach * dy)], state: "pivot");
    }

    /// <summary>The corners 0 .. n-1 must be in counter-clockwise order, with no three on one line.</summary>
    public (int A, int B) Diameter(int n)
    {
        if (n == 2)
        {
            Measure(0, 1);
        }
        if (n <= 2)
        {
            return _pair;
        }
        int j = 2; // the first corner past the edge from 0 to 1
        plane.Mark(j, "active");
        for (int i = 0; i < n; i++)
        {
            int k = (i + 1) % n;
            // One caliper lies along the edge i -> k. Turn the other round to the corner farthest
            // from that edge: the next corner is farther exactly when its triangle is larger.
            Caliper("caliper", i, i, k);
            Caliper("opposite caliper", j, i, k);
            while (Cross(i, k, (j + 1) % n) > Cross(i, k, j))
            {
                plane.Mark(j, "idle");
                j = (j + 1) % n;
                plane.Mark(j, "active");
                Caliper("opposite caliper", j, i, k);
            }
            // j is antipodal to both ends of the edge: the two calipers touch them.
            Measure(i, j);
            Measure(k, j);
        }
        plane.Mark(j, "idle");
        plane.Path("caliper", []);
        plane.Path("opposite caliper", []);
        return _pair;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var outline = new List<(double X, double Y)>();
        foreach (JsonElement corner in input.GetProperty("polygon").EnumerateArray())
        {
            plane.Add(corner[0].GetDouble(), corner[1].GetDouble(), Name(outline.Count));
            outline.Add((corner[0].GetDouble(), corner[1].GetDouble()));
        }
        plane.Path("polygon", outline, closed: true);
        (int a, int b) = new RotatingCalipers(plane, t).Diameter(outline.Count);
        if (a >= 0)
        {
            plane.MarkAll([a, b], "path");
        }
    }
}
