// Chan's algorithm: the convex hull in O(n log h) time, for h corners, by guessing h.
//
// Guess that the hull has at most m corners. Split the points into groups of m, find each group's
// hull by Graham scan, and then wrap the whole set as Jarvis march does, but over the small hulls:
// the next corner is the best of one tangent per small hull, and each tangent is found by binary
// search. If m wrapping steps do not get back to the start, the guess was too small: square it.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class ChansAlgorithm
{
    /// <summary>Point names: A, B, ..., Z, then A1, B1, ...</summary>
    private static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>Twice the signed area of o, a, b: positive when o -> a -> b turns left, zero when they are in line.</summary>
    private static double Cross(TracedPlane plane, int o, int a, int b)
    {
        double ax = plane.X(a) - plane.X(o);
        double ay = plane.Y(a) - plane.Y(o);
        double bx = plane.X(b) - plane.X(o);
        double by = plane.Y(b) - plane.Y(o);
        return ax * by - ay * bx;
    }

    private static double Distance2(TracedPlane plane, int a, int b)
    {
        double dx = plane.X(b) - plane.X(a);
        double dy = plane.Y(b) - plane.Y(a);
        return dx * dx + dy * dy;
    }

    /// <summary>The lowest point, the leftmost of those if several are equally low. It is always a corner.</summary>
    private static int Lowest(TracedPlane plane, List<int> points)
    {
        int best = points[0];
        foreach (int p in points.Skip(1))
        {
            if (plane.Y(p) < plane.Y(best) || (plane.Y(p) == plane.Y(best) && plane.X(p) < plane.X(best)))
            {
                best = p;
            }
        }
        return best;
    }

    /// <summary>The corners of the hull of a few points, counter-clockwise from the lowest (see Graham scan).</summary>
    private static List<int> GrahamScan(TracedPlane plane, List<int> points)
    {
        int pivot = Lowest(plane, points);
        int ByAngle(int a, int b)
        {
            double turn = Cross(plane, pivot, a, b);
            if (turn != 0)
            {
                return turn > 0 ? -1 : 1;
            }
            double near = Distance2(plane, pivot, a);
            double far = Distance2(plane, pivot, b);
            if (near != far)
            {
                return near < far ? -1 : 1;
            }
            return a.CompareTo(b);
        }
        var rest = points.Where(p => p != pivot).ToList();
        rest.Sort(ByAngle);
        var hull = new List<int> { pivot };
        foreach (int p in rest)
        {
            while (hull.Count >= 2 && Cross(plane, hull[^2], hull[^1], p) <= 0)
            {
                hull.RemoveAt(hull.Count - 1);
            }
            hull.Add(p);
        }
        return hull;
    }

    /// <summary>Seen from p, is a a better next corner than b? It is if b lies to its left, or in line but nearer.</summary>
    private static bool Better(TracedPlane plane, int p, int a, int b)
    {
        double turn = Cross(plane, p, a, b);
        return turn > 0 || (turn == 0 && Distance2(plane, p, a) > Distance2(plane, p, b));
    }

    /// <summary>
    /// The corner q of a small hull with the whole hull to the left of p -> q, by binary search.
    /// Walking round the hull, the corners get better (seen from p) up to the tangent and then
    /// worse: a single valley. Whether a step from corner i to i+1 goes downhill, together with
    /// whether i beats corner 0, says on which side of the tangent i lies.
    /// </summary>
    private static int Tangent(TracedPlane plane, List<int> hull, int p)
    {
        int n = hull.Count;
        int at = hull.IndexOf(p);
        if (at >= 0)
        {
            return hull[(at + 1) % n]; // p is a corner of this hull: the next corner round is the tangent
        }
        bool Falls(int i) => Better(plane, p, hull[(i + 1) % n], hull[i]);
        bool startsFalling = Falls(0);
        int lo = 1, hi = n; // find the first corner from 1 on that is at or past the tangent; n stands for corner 0
        while (lo < hi)
        {
            int mid = (lo + hi) / 2;
            plane.Pair(p, hull[mid]);
            bool past = startsFalling
                ? !(Falls(mid) && Better(plane, p, hull[mid], hull[0]))
                : !Falls(mid) && Better(plane, p, hull[mid], hull[0]);
            if (past)
            {
                hi = mid;
            }
            else
            {
                lo = mid + 1;
            }
        }
        return hull[lo % n];
    }

    private static IEnumerable<(double, double)> Positions(TracedPlane plane, List<int> points) =>
        points.Select(p => (plane.X(p), plane.Y(p))).ToList();

    /// <summary>Return the corners of the convex hull, counter-clockwise from the lowest point.</summary>
    public static List<int> Hull(TracedPlane plane, Tracer t, List<int> points)
    {
        int n = points.Count;
        int start = Lowest(plane, points);
        long m = 4;
        int attempt = 1;
        while (true)
        {
            m = Math.Min(m, n);
            t.Set("attempt", attempt);
            t.Set("m", m);
            // Split into groups of m points, in input order, and find the hull of each group.
            var groups = new List<List<int>>();
            for (int k = 0; k < n; k += (int)m)
            {
                groups.Add(points.GetRange(k, (int)Math.Min(m, n - k)));
            }
            var hulls = new List<List<int>>();
            plane.MarkAll(points, "idle");
            for (int g = 0; g < groups.Count; g++)
            {
                foreach (int p in groups[g])
                {
                    plane.Group(p, g);
                }
                List<int> hull = GrahamScan(plane, groups[g]);
                hulls.Add(hull);
                plane.Path($"group {g}", Positions(plane, hull), closed: true);
                var inside = groups[g].Where(p => !hull.Contains(p)).ToList();
                if (inside.Count > 0)
                {
                    plane.MarkAll(inside, "rejected");
                }
            }

            // Wrap: at most m steps, each taking the best of one tangent per small hull.
            var wrap = new List<int> { start };
            plane.Mark(start, "path");
            plane.Path("wrap", [(plane.X(start), plane.Y(start))], state: "active");
            for (long step = 0; step < m; step++)
            {
                int here = wrap[^1];
                var candidates = hulls.Select(hull => Tangent(plane, hull, here)).ToList();
                var others = candidates.Where(q => !wrap.Contains(q)).ToList();
                if (others.Count > 0)
                {
                    plane.MarkAll(others, "frontier");
                }
                int best = candidates[0];
                foreach (int q in candidates.Skip(1))
                {
                    if (Better(plane, here, q, best))
                    {
                        best = q;
                    }
                }
                if (others.Count > 0)
                {
                    plane.MarkAll(others, "idle");
                }
                if (best == start)
                {
                    for (int g = 0; g < groups.Count; g++)
                    {
                        plane.Path($"group {g}", []);
                    }
                    plane.Path("wrap", []);
                    plane.Path("hull", Positions(plane, wrap), closed: true, state: "done");
                    t.Set("corners", wrap.Count);
                    return wrap;
                }
                wrap.Add(best);
                plane.Mark(best, "path");
                plane.Extend("wrap", plane.X(best), plane.Y(best));
            }

            t.Note($"{m} steps and the wrap is still open: the hull has more than {m} corners");
            for (int g = 0; g < groups.Count; g++)
            {
                plane.Path($"group {g}", []);
            }
            m = m * m;
            attempt++;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Inside its group's hull");
        t.Legend("frontier", "Tangent from a group");
        t.Legend("path", "Corner found");
        t.Legend("active", "Wrap so far");
        t.Legend("done", "Convex hull");
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var points = new List<int>();
        int i = 0;
        foreach (JsonElement point in input.GetProperty("points").EnumerateArray())
        {
            points.Add(plane.Add(point[0].GetDouble(), point[1].GetDouble(), Name(i)));
            i++;
        }
        Hull(plane, t, points);
    }
}
