// Welzl's algorithm: the smallest circle around a set of points, in expected linear time.
//
// The points are shuffled, then added one at a time. A point outside the circle so far must lie on
// the new circle, which is found by the same method with that point held on the boundary. Every
// decision is exact: coordinates are whole numbers, and "inside the circle" is the sign of an
// integer determinant. The centre and radius are fractions, turned into floating point only to be
// drawn.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

/// <summary>
/// The circle is kept as the one, two or three points that lie on it. One point: a circle of
/// radius zero. Two: the circle with them at the ends of a diameter. Three: the circle through
/// all of them.
/// </summary>
public sealed class MinimumEnclosingCircle(TracedPlane plane, Tracer t, List<long> xs, List<long> ys)
{
    private const int Steps = 48; // corners of the polygon drawn for a circle
    private const double Turn = 6.283185307179586 / Steps;

    private List<int> _boundary = [];
    private bool _shown; // is a circle on screen?

    /// <summary>A circle around (cx, cy) through (px, py), as a polygon: no square root is needed.</summary>
    private static List<(double X, double Y)> Circle(double cx, double cy, double px, double py)
    {
        double dx = px - cx;
        double dy = py - cy;
        var corners = new List<(double X, double Y)>();
        for (int k = 0; k < Steps; k++)
        {
            double c = Fmath.Cos(k * Turn);
            double s = Fmath.Sin(k * Turn);
            corners.Add((cx + (dx * c - dy * s), cy + (dx * s + dy * c)));
        }
        return corners;
    }

    /// <summary>The squared distance between two points.</summary>
    private long Distance2(int a, int b)
    {
        long dx = xs[b] - xs[a];
        long dy = ys[b] - ys[a];
        return dx * dx + dy * dy;
    }

    /// <summary>Positive when a, b, c run counter-clockwise, negative when clockwise.</summary>
    private long Orientation(int a, int b, int c) =>
        (xs[b] - xs[a]) * (ys[c] - ys[a]) - (ys[b] - ys[a]) * (xs[c] - xs[a]);

    /// <summary>
    /// Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
    /// The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
    /// </summary>
    private long InCircle(int a, int b, int c, int d)
    {
        long adx = xs[a] - xs[d];
        long ady = ys[a] - ys[d];
        long bdx = xs[b] - xs[d];
        long bdy = ys[b] - ys[d];
        long cdx = xs[c] - xs[d];
        long cdy = ys[c] - ys[d];
        long ad = adx * adx + ady * ady;
        long bd = bdx * bdx + bdy * bdy;
        long cd = cdx * cdx + cdy * cdy;
        return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy);
    }

    /// <summary>Is p inside the circle, or on it?</summary>
    private bool Contains(int p)
    {
        if (_boundary.Count == 1)
        {
            int only = _boundary[0];
            return xs[p] == xs[only] && ys[p] == ys[only];
        }
        if (_boundary.Count == 2)
        {
            // Inside the circle on the diameter ab exactly when a and b are seen at a right angle or more.
            int first = _boundary[0];
            int second = _boundary[1];
            return (xs[p] - xs[first]) * (xs[p] - xs[second]) + (ys[p] - ys[first]) * (ys[p] - ys[second]) <= 0;
        }
        int a = _boundary[0];
        int b = _boundary[1];
        int c = _boundary[2];
        long side = InCircle(a, b, c, p);
        return Orientation(a, b, c) > 0 ? side >= 0 : side <= 0;
    }

    /// <summary>Test one point, and show the answer.</summary>
    private bool Test(int p)
    {
        plane.Probe(p);
        bool inside = Contains(p);
        t.Set("test", (p + 1) + (inside ? " is inside" : " is outside"));
        return inside;
    }

    /// <summary>Show the circle through the boundary points, and its squared radius.</summary>
    private void Draw(string state = "active")
    {
        int a = _boundary[0];
        if (_boundary.Count == 1)
        {
            if (_shown)
            {
                plane.Path("circle", []); // it shrinks to the single point
                _shown = false;
            }
            t.Set("radius²", 0);
            return;
        }
        double cx;
        double cy;
        double radius2;
        if (_boundary.Count == 2)
        {
            int b = _boundary[1];
            cx = (double)(xs[a] + xs[b]) / 2;
            cy = (double)(ys[a] + ys[b]) / 2;
            radius2 = (double)Distance2(a, b) / 4;
        }
        else
        {
            int b = _boundary[1];
            int c = _boundary[2];
            // The circumcentre: two exact fractions, one division each.
            long d = 2 * (xs[a] * (ys[b] - ys[c]) + xs[b] * (ys[c] - ys[a]) + xs[c] * (ys[a] - ys[b]));
            long a2 = xs[a] * xs[a] + ys[a] * ys[a];
            long b2 = xs[b] * xs[b] + ys[b] * ys[b];
            long c2 = xs[c] * xs[c] + ys[c] * ys[c];
            long ux = a2 * (ys[b] - ys[c]) + b2 * (ys[c] - ys[a]) + c2 * (ys[a] - ys[b]);
            long uy = a2 * (xs[c] - xs[b]) + b2 * (xs[a] - xs[c]) + c2 * (xs[b] - xs[a]);
            cx = (double)ux / d;
            cy = (double)uy / d;
            // The radius is |ab| |bc| |ca| / d, so its square is one exact fraction too.
            long product = Distance2(a, b) * Distance2(b, c) * Distance2(c, a);
            radius2 = (double)product / (d * d);
        }
        plane.Path("circle", Circle(cx, cy, xs[a], ys[a]), closed: true, state: state);
        _shown = true;
        t.Set("radius²", radius2);
    }

    /// <summary>Return the one, two or three of the points 0 .. n-1 that lie on their smallest circle.</summary>
    public List<int> Solve(int n)
    {
        _boundary = [0];
        Draw();
        plane.Mark(0, "visited");
        for (int i = 1; i < n; i++)
        {
            if (!Test(i))
            {
                // i is outside the smallest circle of the points before it, so it lies on the
                // smallest circle of them all. Start again with i held on the boundary.
                plane.Mark(i, "pivot");
                _boundary = [i];
                Draw();
                for (int j = 0; j < i; j++)
                {
                    if (!Test(j))
                    {
                        // Now i and j are both on the boundary.
                        plane.Mark(j, "pivot");
                        _boundary = [i, j];
                        Draw();
                        for (int k = 0; k < j; k++)
                        {
                            if (!Test(k))
                            {
                                // Three points fix the circle.
                                _boundary = [i, j, k];
                                Draw();
                            }
                        }
                        plane.Mark(j, "visited");
                    }
                }
            }
            plane.Mark(i, "visited");
        }
        Draw("done");
        return _boundary;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Held on the circle");
        t.Legend("visited", "Added");
        // Shuffle first, then number the points in the order they will be added.
        List<JsonElement> points = input.GetProperty("points").EnumerateArray().ToList();
        List<int> order = Enumerable.Range(0, points.Count).ToList();
        new Prng(input.GetProperty("seed").GetUInt64()).Shuffle(order);
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var xs = new List<long>();
        var ys = new List<long>();
        for (int k = 0; k < order.Count; k++)
        {
            JsonElement point = points[order[k]];
            xs.Add(point[0].GetInt64());
            ys.Add(point[1].GetInt64());
            plane.Add(xs[k], ys[k], (k + 1).ToString());
        }
        t.Note("The points are shuffled, and numbered in the order they are added");
        List<int> boundary = new MinimumEnclosingCircle(plane, t, xs, ys).Solve(xs.Count);
        plane.MarkAll(boundary, "path");
    }
}
