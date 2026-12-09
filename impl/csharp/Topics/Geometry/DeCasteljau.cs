// De Casteljau's algorithm: a point of a Bezier curve by repeated linear interpolation.
//
// For a parameter t between 0 and 1, replace each pair of neighbouring control points by the
// point a fraction t of the way from the first to the second. That leaves one point fewer. Do it
// again with the new points, and again, until one point is left: it is the curve's point at t.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class DeCasteljau
{
    /// <summary>The colour of each level of the construction.</summary>
    private static readonly string[] Levels = ["frontier", "active", "pivot", "visited", "target"];

    /// <summary>The name of each level's points: Q0, Q1, ... then R0, R1, ...; the last point is B.</summary>
    private const string Letters = "QRSTUVWXYZ";

    /// <summary>The number a fraction t of the way from a to b.</summary>
    public static double Lerp(double a, double b, double t) => (1 - t) * a + t * b;

    /// <summary>The curve's point at t, drawing the construction: each level of interpolated points and the lines through them.</summary>
    public static (double X, double Y) Point(TracedPlane plane, double tValue, List<int> control)
    {
        List<int> level = control;
        var made = new List<int>();
        int depth = 0;
        while (level.Count > 1)
        {
            depth++;
            var below = new List<int>();
            for (int i = 0; i + 1 < level.Count; i++)
            {
                plane.Pair(level[i], level[i + 1]);
                double x = Lerp(plane.X(level[i]), plane.X(level[i + 1]), tValue);
                double y = Lerp(plane.Y(level[i]), plane.Y(level[i + 1]), tValue);
                if (level.Count == 2)
                {
                    below.Add(plane.Add(x, y, "B", "diamond"));
                }
                else
                {
                    below.Add(plane.Add(x, y, $"{Letters[(depth - 1) % Letters.Length]}{i}"));
                }
            }
            made.AddRange(below);
            if (below.Count > 1)
            {
                string state = Levels[(depth - 1) % Levels.Length];
                plane.MarkAll(below, state);
                plane.Path($"level {depth}", below.Select(p => (plane.X(p), plane.Y(p))).ToList(), state: state);
            }
            level = below;
        }
        int point = level[0];
        plane.Mark(point, "path");
        double px = plane.X(point), py = plane.Y(point);
        // Clear the construction away before the next t.
        plane.RemoveAll(made);
        for (int d = 1; d < depth; d++)
        {
            plane.Path($"level {d}", []);
        }
        return (px, py);
    }

    /// <summary>The curve at t = 0, 1/steps, 2/steps, ..., 1.</summary>
    public static List<(double X, double Y)> TraceCurve(TracedPlane plane, Tracer t, List<int> control, int steps)
    {
        var curve = new List<(double X, double Y)>();
        for (int k = 0; k <= steps; k++)
        {
            double tValue = (double)k / steps;
            t.Set("t", tValue);
            var (x, y) = Point(plane, tValue, control);
            curve.Add((x, y));
            if (k == 0)
            {
                plane.Path("curve", curve, state: "done");
            }
            else
            {
                plane.Extend("curve", x, y);
            }
        }
        return curve;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("tree", "Control polygon");
        t.Legend("frontier", "Level 1");
        t.Legend("active", "Level 2");
        t.Legend("pivot", "Level 3");
        t.Legend("visited", "Level 4");
        t.Legend("path", "Point on the curve");
        t.Legend("done", "Curve");
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var control = new List<int>();
        foreach (JsonElement point in input.GetProperty("points").EnumerateArray())
        {
            control.Add(plane.Add(point[0].GetDouble(), point[1].GetDouble(), $"P{control.Count}"));
        }
        plane.Path("control polygon", control.Select(p => (plane.X(p), plane.Y(p))).ToList(), state: "tree");
        TraceCurve(plane, t, control, input.GetProperty("steps").GetInt32());
    }
}
