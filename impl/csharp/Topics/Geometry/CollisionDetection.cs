// Collision detection between two convex polygons: a quick test on their bounding boxes, then the separating
// axis theorem (SAT) and the Gilbert-Johnson-Keerthi algorithm (GJK).
//
// Two convex shapes are apart exactly when some line separates them, and then one such line is parallel to an
// edge of one of them. SAT projects both polygons onto the normal of every edge: a gap on any axis proves they
// are apart, and if every axis overlaps, the smallest overlap gives the shortest push that separates them.
// GJK asks the same question of the Minkowski difference A - B, the set of all a - b: the shapes meet exactly
// when it contains the origin. It builds a triangle of points of A - B, each found by a support query (the
// point furthest in a direction), always heading towards the origin, until the triangle holds the origin or
// a support point fails to get past it.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class CollisionDetection
{
    private const int MaxSteps = 32; // GJK never needs this many steps on the shapes here; it only guards against looping

    /// <summary>Newton's method from above: each step lands nearer the root, until it stops getting smaller.</summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double r = x > 1.0 ? x : 1.0;
        while (true)
        {
            double next = 0.5 * (r + x / r);
            if (next >= r)
            {
                return r;
            }
            r = next;
        }
    }

    private static double Dot((double X, double Y) a, (double X, double Y) b) => a.X * b.X + a.Y * b.Y;

    private static double Cross((double X, double Y) a, (double X, double Y) b) => a.X * b.Y - a.Y * b.X;

    /// <summary>The number to two decimal places, written the same way in every language.</summary>
    private static string TwoPlaces(double value)
    {
        int hundredths = (int)(Math.Abs(value) * 100.0 + 0.5);
        string text = $"{hundredths / 100}.{hundredths % 100 / 10}{hundredths % 10}";
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /// <summary>The axis-aligned bounding box: least x, least y, greatest x, greatest y.</summary>
    private static (double X0, double Y0, double X1, double Y1) Box(List<(double X, double Y)> poly) =>
        (poly.Min(p => p.X), poly.Min(p => p.Y), poly.Max(p => p.X), poly.Max(p => p.Y));

    /// <summary>The interval the polygon covers along the axis, in units of the axis's length squared.</summary>
    private static (double Lo, double Hi) Projection(List<(double X, double Y)> poly, (double X, double Y) axis)
    {
        double lo = Dot(poly[0], axis), hi = lo;
        for (int k = 1; k < poly.Count; k++)
        {
            double d = Dot(poly[k], axis);
            lo = Math.Min(lo, d);
            hi = Math.Max(hi, d);
        }
        return (lo, hi);
    }

    /// <summary>
    /// Project both polygons onto every edge normal. Returns null on finding a gap, or else the shortest
    /// vector that pushes B out of A (zero length when they only touch).
    /// </summary>
    public static (double X, double Y)? Sat(List<(double X, double Y)> a, List<(double X, double Y)> b, TracedPlane shapes,
        TracedGrid axes, double reach, Tracer t)
    {
        (double X, double Y)? best = null;
        int bestRow = -1;
        double least = 0.0; // the shortest push found so far
        foreach (var (owner, poly) in new[] { ("A", a), ("B", b) })
        {
            for (int i = 0; i < poly.Count; i++)
            {
                var p = poly[i];
                var q = poly[(i + 1) % poly.Count];
                (double X, double Y) axis = (q.Y - p.Y, p.X - q.X); // the outward normal of edge p -> q
                double length2 = Dot(axis, axis);
                double unit = SquareRoot(length2);
                var (aLo, aHi) = Projection(a, axis);
                var (bLo, bHi) = Projection(b, axis);
                // Distances along the axis are the projections divided by the axis's length.
                int row = axes.AddRow($"{owner}{i + 1}");
                axes.SetReal(row, 0, aLo / unit);
                axes.SetReal(row, 1, aHi / unit);
                axes.SetReal(row, 2, bLo / unit);
                axes.SetReal(row, 3, bHi / unit);
                // The axis through the origin, across the plane, with each projection drawn along it.
                double stretch = reach / unit;
                shapes.Path("axis", [(-axis.X * stretch, -axis.Y * stretch), (axis.X * stretch, axis.Y * stretch)]);
                shapes.Path("A on axis", [(axis.X * aLo / length2, axis.Y * aLo / length2),
                    (axis.X * aHi / length2, axis.Y * aHi / length2)], state: "frontier");
                shapes.Path("B on axis", [(axis.X * bLo / length2, axis.Y * bLo / length2),
                    (axis.X * bHi / length2, axis.Y * bHi / length2)], state: "tree");
                // B can leave by moving along the axis either way; the shorter way is the overlap.
                double forward = aHi - bLo, backward = bHi - aLo;
                double overlap = Math.Min(forward, backward);
                if (overlap < 0.0)
                {
                    axes.SetText(row, 4, "gap");
                    axes.Mark(row, 4, "rejected");
                    t.Note($"Axis {owner}{i + 1} shows a gap: a line along edge {owner}{i + 1} separates the shapes");
                    return null;
                }
                double depth = overlap / unit;
                axes.SetReal(row, 4, depth);
                if (best is null || depth < least)
                {
                    if (bestRow >= 0)
                    {
                        axes.Mark(bestRow, 4, "idle");
                    }
                    least = depth;
                    bestRow = row;
                    axes.Mark(row, 4, "path");
                    double sign = forward <= backward ? 1.0 : -1.0;
                    best = (sign * axis.X * overlap / length2, sign * axis.Y * overlap / length2);
                }
            }
        }
        shapes.Path("axis", []);
        shapes.Path("A on axis", []);
        shapes.Path("B on axis", []);
        return best;
    }

    /// <summary>The vertex furthest in direction d; ties go to the earlier vertex.</summary>
    private static (double X, double Y) Support(List<(double X, double Y)> poly, (double X, double Y) d)
    {
        var best = poly[0];
        for (int k = 1; k < poly.Count; k++)
        {
            if (Dot(poly[k], d) > Dot(best, d))
            {
                best = poly[k];
            }
        }
        return best;
    }

    private static string Whole(double x) => x >= 0.0 ? ((int)x).ToString() : "-" + ((int)-x).ToString();

    private static string PointText((double X, double Y) p) => "(" + Whole(p.X) + ", " + Whole(p.Y) + ")";

    /// <summary>Whether the closed polygons meet: does A - B contain the origin? Null if it gives up after MaxSteps.</summary>
    public static bool? Gjk(List<(double X, double Y)> a, List<(double X, double Y)> b, TracedPlane diff, Tracer t)
    {
        (double X, double Y) Minkowski((double X, double Y) d)
        {
            var p = Support(a, d);
            var q = Support(b, (-d.X, -d.Y));
            return (p.X - q.X, p.Y - q.Y);
        }

        (double X, double Y) d = (1.0, 0.0);
        var simplex = new List<(double X, double Y)> { Minkowski(d) };
        diff.Path("simplex", simplex, state: "active");
        if (simplex[0].X == 0.0 && simplex[0].Y == 0.0)
        {
            return true;
        }
        d = (-simplex[0].X, -simplex[0].Y);
        for (int step = 0; step < MaxSteps; step++)
        {
            var last = simplex[^1];
            diff.Path("direction", [last, (last.X + d.X * 0.5, last.Y + d.Y * 0.5)], state: "frontier");
            var p = Minkowski(d);
            t.Set("support", PointText(p));
            if (Dot(p, d) < 0.0)
            {
                diff.Path("direction", []);
                t.Note("The furthest point of A - B in that direction stops short of the origin: the shapes are apart");
                return false;
            }
            simplex.Add(p);
            diff.Path("simplex", simplex, closed: simplex.Count == 3, state: "active");
            if (simplex.Count == 2)
            {
                var (q, newest) = (simplex[0], simplex[1]);
                (double X, double Y) edge = (q.X - newest.X, q.Y - newest.Y);
                (double X, double Y) toOrigin = (-newest.X, -newest.Y);
                double turn = Cross(edge, toOrigin);
                if (turn == 0.0) // the origin is on the line through the two points, and between them
                {
                    diff.Path("direction", []);
                    t.Note("The origin lies on the segment between the two points: A - B reaches it, so the shapes meet");
                    return true;
                }
                d = turn > 0.0 ? (-edge.Y, edge.X) : (edge.Y, -edge.X);
            }
            else
            {
                var (c, q, newest) = (simplex[0], simplex[1], simplex[2]);
                (double X, double Y) toOrigin = (-newest.X, -newest.Y);
                (double X, double Y) ab = (q.X - newest.X, q.Y - newest.Y);
                (double X, double Y) ac = (c.X - newest.X, c.Y - newest.Y);
                (double X, double Y) abOut = Cross(ab, ac) < 0.0 ? (-ab.Y, ab.X) : (ab.Y, -ab.X); // normal of ab, away from c
                (double X, double Y) acOut = Cross(ac, ab) < 0.0 ? (-ac.Y, ac.X) : (ac.Y, -ac.X); // normal of ac, away from q
                if (Dot(abOut, toOrigin) > 0.0)
                {
                    simplex = [q, newest];
                    d = abOut;
                }
                else if (Dot(acOut, toOrigin) > 0.0)
                {
                    simplex = [c, newest];
                    d = acOut;
                }
                else
                {
                    diff.Path("direction", []);
                    t.Note("The triangle holds the origin: A - B contains it, so the shapes meet");
                    return true;
                }
                diff.Path("simplex", simplex, state: "active");
            }
        }
        return null;
    }

    /// <summary>The convex hull, counterclockwise (Andrew's monotone chain).</summary>
    public static List<(double X, double Y)> Hull(List<(double X, double Y)> points)
    {
        var pts = points.Distinct().OrderBy(p => p.X).ThenBy(p => p.Y).ToList();
        if (pts.Count < 3)
        {
            return pts;
        }
        static bool TurnsLeft(List<(double X, double Y)> chain, (double X, double Y) p)
        {
            var a = chain[^2];
            var b = chain[^1];
            return Cross((b.X - a.X, b.Y - a.Y), (p.X - a.X, p.Y - a.Y)) > 0.0;
        }
        var lower = new List<(double X, double Y)>();
        foreach (var p in pts)
        {
            while (lower.Count >= 2 && !TurnsLeft(lower, p))
            {
                lower.RemoveAt(lower.Count - 1);
            }
            lower.Add(p);
        }
        var upper = new List<(double X, double Y)>();
        for (int k = pts.Count - 1; k >= 0; k--)
        {
            while (upper.Count >= 2 && !TurnsLeft(upper, pts[k]))
            {
                upper.RemoveAt(upper.Count - 1);
            }
            upper.Add(pts[k]);
        }
        return [.. lower.Take(lower.Count - 1), .. upper.Take(upper.Count - 1)];
    }

    /// <summary>A square view around the points and the origin, with a margin.</summary>
    private static (double Lo, double Hi) Bounds(IEnumerable<(double X, double Y)> points)
    {
        double lo = 0.0, hi = 0.0;
        foreach (var (x, y) in points)
        {
            lo = Math.Min(lo, Math.Min(x, y));
            hi = Math.Max(hi, Math.Max(x, y));
        }
        return (lo - 2.0, hi + 2.0);
    }

    private static JsonElement Square(double lo, double hi) =>
        JsonSerializer.SerializeToElement(new { x_min = lo, x_max = hi, y_min = lo, y_max = hi });

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "A");
        t.Legend("tree", "B");
        t.Legend("active", "Simplex");
        t.Legend("path", "Push-out");
        static List<(double X, double Y)> Read(JsonElement list) =>
            list.EnumerateArray().Select(p => (p[0].GetDouble(), p[1].GetDouble())).ToList();
        var a = Read(input.GetProperty("a"));
        var b = Read(input.GetProperty("b"));
        var (lo, hi) = Bounds(a.Concat(b));
        TracedPlane shapes = t.Plane("shapes", Square(lo, hi));
        shapes.Path("A", a, state: "frontier", fill: true);
        shapes.Path("B", b, state: "tree", fill: true);

        // Broad phase: boxes are cheap to compare, and boxes that miss each other prove the shapes miss.
        var (ax0, ay0, ax1, ay1) = Box(a);
        var (bx0, by0, bx1, by1) = Box(b);
        shapes.Path("box A", [(ax0, ay0), (ax1, ay0), (ax1, ay1), (ax0, ay1)], closed: true, state: "frontier");
        shapes.Path("box B", [(bx0, by0), (bx1, by0), (bx1, by1), (bx0, by1)], closed: true, state: "tree");
        if (ax1 < bx0 || bx1 < ax0 || ay1 < by0 || by1 < ay0)
        {
            t.Note("The bounding boxes do not overlap: the shapes cannot touch, and no closer test is needed");
            return;
        }
        t.Note("The bounding boxes overlap, so look closer");

        TracedGrid axes = t.Table("axes", [], ["A from", "A to", "B from", "B to", "overlap"]);
        var push = Sat(a, b, shapes, axes, hi - lo, t);
        if (push is { } shove)
        {
            double length2 = Dot(shove, shove);
            if (length2 == 0.0)
            {
                t.Note("Every axis overlaps, the least by nothing: the shapes touch");
            }
            else
            {
                var moved = b.Select(p => (p.X + shove.X, p.Y + shove.Y)).ToList();
                shapes.Path("push-out", [(0.0, 0.0), shove], state: "path");
                shapes.Path("B pushed out", moved, closed: true, state: "path");
                t.Note($"Every axis overlaps: they collide. Pushing B by ({TwoPlaces(shove.X)}, {TwoPlaces(shove.Y)}), "
                    + $"{TwoPlaces(SquareRoot(length2))} long, separates them");
            }
        }

        var differences = Hull(a.SelectMany(p => b.Select(q => (p.X - q.X, p.Y - q.Y))).ToList());
        var (dlo, dhi) = Bounds(differences);
        TracedPlane diff = t.Plane("A - B", Square(dlo, dhi));
        diff.Path("A - B", differences, state: "visited", fill: true);
        int origin = diff.Add(0.0, 0.0, "origin", "diamond");
        diff.Mark(origin, "target");
        t.Note("GJK: does A - B contain the origin?");
        bool? met = Gjk(a, b, diff, t);
        t.Set("GJK", met == true ? "meet" : met == false ? "apart" : "no answer");
    }
}
