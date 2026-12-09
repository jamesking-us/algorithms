// Ear clipping: triangulate a simple polygon by cutting off one ear at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class EarClipping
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

    /// <summary>The shoelace formula: positive when the corners run counter-clockwise.</summary>
    private static double TwiceArea(TracedPlane plane, IReadOnlyList<int> corners)
    {
        double total = 0.0;
        for (int i = 0; i < corners.Count; i++)
        {
            int a = corners[i];
            int b = corners[(i + 1) % corners.Count];
            total += plane.X(a) * plane.Y(b) - plane.X(b) * plane.Y(a);
        }
        return total;
    }

    /// <summary>Is p inside the counter-clockwise triangle a, b, c, or on its boundary?</summary>
    private static bool InTriangle(TracedPlane plane, int a, int b, int c, int p) =>
        Cross(plane, a, b, p) >= 0 && Cross(plane, b, c, p) >= 0 && Cross(plane, c, a, p) >= 0;

    /// <summary>Where the points are, for drawing a line through them.</summary>
    private static List<(double X, double Y)> Corners(TracedPlane plane, IEnumerable<int> points) =>
        points.Select(p => (plane.X(p), plane.Y(p))).ToList();

    /// <summary>Can the corner polygon[k] be cut off, along the diagonal between its two neighbours?</summary>
    private static bool IsEar(TracedPlane plane, Tracer t, List<int> polygon, int k)
    {
        int m = polygon.Count;
        int a = polygon[(k + m - 1) % m];
        int b = polygon[k];
        int c = polygon[(k + 1) % m];
        plane.Path("candidate", Corners(plane, [a, b, c]), closed: true, state: "active");
        // The polygon must turn left at b, or the triangle lies outside it.
        if (Cross(plane, a, b, c) <= 0)
        {
            t.Set("test", Name(b) + " is a reflex corner");
            return false;
        }
        // No other corner may lie in the triangle. Only a reflex corner can, so only those are tested.
        for (int i = 0; i < m; i++)
        {
            int v = polygon[i];
            if (v == a || v == b || v == c)
            {
                continue;
            }
            if (Cross(plane, polygon[(i + m - 1) % m], v, polygon[(i + 1) % m]) > 0)
            {
                continue; // convex
            }
            plane.Pair(b, v);
            if (InTriangle(plane, a, b, c, v))
            {
                t.Set("test", Name(v) + " is inside");
                return false;
            }
        }
        t.Set("test", Name(b) + " is an ear");
        return true;
    }

    /// <summary>Return n - 2 triangles that cover the simple polygon with corners 0 .. n-1, in order.</summary>
    public static List<(int A, int B, int C)> Triangulate(TracedPlane plane, Tracer t, int n)
    {
        List<int> polygon = Enumerable.Range(0, n).ToList();
        if (TwiceArea(plane, polygon) < 0)
        {
            polygon.Reverse();
            t.Note("The corners run clockwise: walk them the other way, so that the inside is on the left");
        }
        var triangles = new List<(int A, int B, int C)>();
        int k = 0;
        int misses = 0; // corners tested since the last ear; a simple polygon always has an ear
        while (polygon.Count > 3 && misses < polygon.Count)
        {
            int m = polygon.Count;
            plane.Mark(polygon[k], "active");
            if (IsEar(plane, t, polygon, k))
            {
                int a = polygon[(k + m - 1) % m];
                int b = polygon[k];
                int c = polygon[(k + 1) % m];
                triangles.Add((a, b, c));
                plane.Path("triangle " + Name(a) + Name(b) + Name(c), Corners(plane, [a, b, c]), closed: true, state: "done");
                plane.Mark(b, "done");
                polygon.RemoveAt(k);
                plane.Path("polygon", Corners(plane, polygon), closed: true);
                t.Set("triangles", triangles.Count);
                k %= polygon.Count; // go on with the corner after the ear
                misses = 0;
            }
            else
            {
                plane.Mark(polygon[k], "idle");
                k = (k + 1) % m;
                misses++;
            }
        }
        plane.Path("candidate", []);
        if (polygon.Count == 3)
        {
            int a = polygon[0];
            int b = polygon[1];
            int c = polygon[2];
            triangles.Add((a, b, c));
            plane.Path("triangle " + Name(a) + Name(b) + Name(c), Corners(plane, polygon), closed: true, state: "done");
            t.Set("triangles", triangles.Count);
        }
        return triangles;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Clipped");
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var all = new List<int>();
        foreach (JsonElement corner in input.GetProperty("polygon").EnumerateArray())
        {
            all.Add(plane.Add(corner[0].GetDouble(), corner[1].GetDouble(), Name(all.Count)));
        }
        int n = all.Count;
        plane.Path("polygon", Corners(plane, all), closed: true);
        Triangulate(plane, t, n);
        plane.Path("polygon", Corners(plane, all), closed: true);
    }
}
