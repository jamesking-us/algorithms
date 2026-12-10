// Catmull-Rom spline: a smooth curve through every control point, built one segment at a time.
//
// The segment from P[i] to P[i+1] is a cubic that leaves P[i] along a tangent taken from its
// neighbours P[i-1] and P[i+1], and arrives at P[i+1] along a tangent taken from P[i] and P[i+2].
// How far apart the points are counted to be (the knot spacing, |P[i+1] - P[i]| to the power
// alpha) decides how much the curve overshoots: alpha 0 is uniform, 1/2 centripetal, 1 chordal.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class CatmullRomSpline
{
    /// <summary>The colour of the curve drawn for each alpha in turn.</summary>
    private static readonly string[] States = ["done", "path", "target"];

    /// <summary>The usual names of the three common choices of alpha.</summary>
    public static string Name(double alpha) =>
        alpha == 0.0 ? "uniform" : alpha == 0.5 ? "centripetal" : alpha == 1.0 ? "chordal" : "other";

    /// <summary>|b - a| to the power alpha, as exp(alpha * log(|b - a|^2) / 2). Equal points count as 1 apart.</summary>
    public static double KnotGap(double ax, double ay, double bx, double by, double alpha)
    {
        double dx = bx - ax;
        double dy = by - ay;
        double d2 = dx * dx + dy * dy;
        if (d2 == 0.0)
        {
            return 1.0;
        }
        return Fmath.Exp(alpha * Fmath.Log(d2) / 2.0);
    }

    /// <summary>
    /// The tangent at point i, scaled to a segment whose knot gap is `span`. It blends the chord into i
    /// and the chord out of i, each divided by its knot gap. With equal gaps it is (P[i+1] - P[i-1]) / 2.
    /// </summary>
    public static (double X, double Y) Tangent(List<double> xs, List<double> ys, List<double> gaps, int i, double span)
    {
        double g0 = gaps[i - 1]; // from i-1 to i
        double g1 = gaps[i]; // from i to i+1
        double tx = (xs[i] - xs[i - 1]) / g0 - (xs[i + 1] - xs[i - 1]) / (g0 + g1) + (xs[i + 1] - xs[i]) / g1;
        double ty = (ys[i] - ys[i - 1]) / g0 - (ys[i + 1] - ys[i - 1]) / (g0 + g1) + (ys[i + 1] - ys[i]) / g1;
        return (tx * span, ty * span); // per unit of the segment's own parameter, which runs from 0 to 1
    }

    /// <summary>The cubic that starts at p with slope m and ends at q with slope n, at s between 0 and 1.</summary>
    public static double Hermite(double p, double m, double q, double n, double s)
    {
        double s2 = s * s;
        double s3 = s2 * s;
        return (2.0 * s3 - 3.0 * s2 + 1.0) * p + (s3 - 2.0 * s2 + s) * m + (-2.0 * s3 + 3.0 * s2) * q + (s3 - s2) * n;
    }

    /// <summary>The control points steering segment `seg`: its two ends and their outer neighbours.</summary>
    private static List<int> Neighbourhood(List<int> control, int seg)
    {
        var points = new List<int>();
        for (int k = Math.Max(seg - 1, 0); k < Math.Min(seg + 3, control.Count); k++)
        {
            points.Add(control[k]);
        }
        return points;
    }

    /// <summary>Draw the spline through the control points, `steps` pieces per segment. Returns the points drawn.</summary>
    public static List<(double X, double Y)> Draw(TracedPlane plane, Tracer t, List<int> control, double alpha, int steps,
        string curve, string state)
    {
        int n = control.Count;
        // One extra point at each end, the mirror image of the second point, so every segment has four.
        var xs = new List<double> { 2.0 * plane.X(control[0]) - plane.X(control[1]) };
        var ys = new List<double> { 2.0 * plane.Y(control[0]) - plane.Y(control[1]) };
        foreach (int p in control)
        {
            xs.Add(plane.X(p));
            ys.Add(plane.Y(p));
        }
        xs.Add(2.0 * plane.X(control[n - 1]) - plane.X(control[n - 2]));
        ys.Add(2.0 * plane.Y(control[n - 1]) - plane.Y(control[n - 2]));
        var gaps = new List<double>();
        for (int k = 0; k + 1 < xs.Count; k++)
        {
            gaps.Add(KnotGap(xs[k], ys[k], xs[k + 1], ys[k + 1], alpha));
        }

        var drawn = new List<(double X, double Y)> { (xs[1], ys[1]) };
        plane.Path(curve, drawn, state: state);
        for (int seg = 0; seg < n - 1; seg++)
        {
            int a = seg + 1; // the segment runs from xs[a] to xs[a + 1]; xs[a - 1] and xs[a + 2] steer it
            t.Set("segment", $"P{seg} to P{seg + 1}");
            plane.MarkAll(Neighbourhood(control, seg), "frontier");
            plane.MarkAll([control[seg], control[seg + 1]], "active");
            var (mx, my) = Tangent(xs, ys, gaps, a, gaps[a]);
            var (nx, ny) = Tangent(xs, ys, gaps, a + 1, gaps[a]);
            // A third of each tangent, drawn from its end of the segment: the handles of the same curve as a Bezier.
            plane.Path("tangents", [(xs[a] + mx / 3.0, ys[a] + my / 3.0), (xs[a], ys[a])], state: "pivot");
            plane.Path("arriving tangent", [(xs[a + 1], ys[a + 1]), (xs[a + 1] - nx / 3.0, ys[a + 1] - ny / 3.0)],
                state: "pivot");
            for (int k = 1; k <= steps; k++)
            {
                double s = (double)k / steps;
                double x = Hermite(xs[a], mx, xs[a + 1], nx, s);
                double y = Hermite(ys[a], my, ys[a + 1], ny, s);
                drawn.Add((x, y));
                plane.Extend(curve, x, y);
            }
            plane.MarkAll(Neighbourhood(control, seg), "idle");
        }
        plane.Path("tangents", []);
        plane.Path("arriving tangent", []);
        return drawn;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("tree", "Control polygon");
        t.Legend("active", "Ends of the segment");
        t.Legend("frontier", "Neighbours that set the tangents");
        t.Legend("pivot", "Tangent handles");
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var control = new List<int>();
        foreach (JsonElement point in input.GetProperty("points").EnumerateArray())
        {
            control.Add(plane.Add(point[0].GetDouble(), point[1].GetDouble(), $"P{control.Count}"));
        }
        plane.Path("control polygon", control.Select(p => (plane.X(p), plane.Y(p))), state: "tree");
        int k = 0;
        foreach (JsonElement value in input.GetProperty("alphas").EnumerateArray())
        {
            double alpha = value.GetDouble();
            string state = States[k % States.Length];
            t.Legend(state, $"Curve, {Name(alpha)}");
            t.Set("alpha", alpha);
            t.Note($"The {Name(alpha)} spline");
            Draw(plane, t, control, alpha, input.GetProperty("steps").GetInt32(), $"{Name(alpha)} curve", state);
            k++;
        }
    }
}
