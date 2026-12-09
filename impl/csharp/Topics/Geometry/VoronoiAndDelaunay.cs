// Delaunay triangulation by Bowyer-Watson, then the Voronoi diagram as its dual.
//
// The tests that decide anything are exact: coordinates are whole numbers and the in-circle
// test is an integer determinant. Circumcentres are fractions, and are turned into floating
// point only to be drawn.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

/// <summary>
/// Triangles are arrays [a, b, c] of vertex numbers in counter-clockwise order. Vertices
/// 0 .. n-1 are the points; n, n+1 and n+2 are the corners of the super-triangle.
/// </summary>
public sealed class VoronoiAndDelaunay
{
    // A triangle far larger than the picture that holds every point (0..60): its corners lie
    // far outside the plane, so the edges that reach them leave the picture.
    private static readonly long[][] Super = [[-9973, -10007], [10039, -9967], [31, 10009]];
    private const int Steps = 48; // corners of the polygon drawn for a circle
    private const double Turn = 6.283185307179586 / Steps;

    private readonly Tracer _t;
    private readonly TracedPlane _plane;
    private readonly int _n;
    private readonly List<long> _xs;
    private readonly List<long> _ys;
    private List<int[]> _triangles = [];
    private readonly HashSet<(int, int)> _drawn = []; // the edges on screen
    private readonly List<(int U, int V)> _fan = []; // the edges made by the last insertion
    private int _tests;

    public VoronoiAndDelaunay(Tracer t, TracedPlane plane, List<long> xs, List<long> ys)
    {
        _t = t;
        _plane = plane;
        _n = xs.Count;
        _xs = [.. xs];
        _ys = [.. ys];
        foreach (long[] corner in Super)
        {
            _xs.Add(corner[0]);
            _ys.Add(corner[1]);
        }
    }

    /// <summary>Point names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>
    /// Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
    /// The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
    /// </summary>
    public static long InCircle(long ax, long ay, long bx, long by, long cx, long cy, long dx, long dy)
    {
        long adx = ax - dx;
        long ady = ay - dy;
        long bdx = bx - dx;
        long bdy = by - dy;
        long cdx = cx - dx;
        long cdy = cy - dy;
        long ad = adx * adx + ady * ady;
        long bd = bdx * bdx + bdy * bdy;
        long cd = cdx * cdx + cdy * cdy;
        return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy);
    }

    /// <summary>The centre of the circle through a, b and c: two exact fractions, one division each.</summary>
    public static (double X, double Y) Circumcentre(long ax, long ay, long bx, long by, long cx, long cy)
    {
        long d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
        long a2 = ax * ax + ay * ay;
        long b2 = bx * bx + by * by;
        long c2 = cx * cx + cy * cy;
        long ux = a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by);
        long uy = a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax);
        return ((double)ux / d, (double)uy / d);
    }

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

    /// <summary>Does the triangle have the directed edge u -> v?</summary>
    private static bool HasEdge(int[] triangle, int u, int v)
    {
        for (int k = 0; k < 3; k++)
        {
            if (triangle[k] == u && triangle[(k + 1) % 3] == v)
            {
                return true;
            }
        }
        return false;
    }

    private bool IsSuper(int v) => v >= _n;

    private bool UsesSuper(int[] tri) => IsSuper(tri[0]) || IsSuper(tri[1]) || IsSuper(tri[2]);

    // -- drawing edges -------------------------------------------------------------

    private void DrawEdge(int u, int v, string? state)
    {
        int a = Math.Min(u, v), b = Math.Max(u, v);
        if (IsSuper(a))
        {
            return; // both ends are far outside the picture
        }
        _drawn.Add((a, b));
        _plane.Path($"edge {a} {b}", [(_xs[a], _ys[a]), (_xs[b], _ys[b])], state: state);
    }

    private void EraseEdge(int u, int v)
    {
        int a = Math.Min(u, v), b = Math.Max(u, v);
        if (_drawn.Remove((a, b)))
        {
            _plane.Path($"edge {a} {b}", []);
        }
    }

    // -- Bowyer-Watson -------------------------------------------------------------

    public List<int[]> Triangulate()
    {
        _triangles.Add([_n, _n + 1, _n + 2]);
        _t.Note("Start with one huge triangle around every point; its corners are far outside the picture");
        for (int p = 0; p < _n; p++)
        {
            Insert(p);
        }
        RemoveSuper();
        return _triangles;
    }

    /// <summary>Is point p strictly inside the circle through the triangle's corners?</summary>
    private bool Contains(int[] tri, int p) =>
        InCircle(_xs[tri[0]], _ys[tri[0]], _xs[tri[1]], _ys[tri[1]], _xs[tri[2]], _ys[tri[2]], _xs[p], _ys[p]) > 0;

    /// <summary>Remove every triangle whose circle holds p, then join p to the edge of the hole.</summary>
    private void Insert(int p)
    {
        foreach ((int u, int v) in _fan)
        {
            DrawEdge(u, v, null);
        }
        _fan.Clear();
        _plane.Mark(p, "active");

        var bad = new List<int[]>();
        var kept = new List<int[]>();
        foreach (int[] triangle in _triangles)
        {
            _tests++;
            if (Contains(triangle, p))
            {
                bad.Add(triangle);
            }
            else
            {
                kept.Add(triangle);
            }
        }
        _t.Set("in-circle tests", _tests);
        _t.Set("cavity triangles", bad.Count);
        int circles = 0;
        foreach (int[] tri in bad)
        {
            if (!UsesSuper(tri))
            {
                var (centreX, centreY) = Circumcentre(_xs[tri[0]], _ys[tri[0]], _xs[tri[1]], _ys[tri[1]], _xs[tri[2]], _ys[tri[2]]);
                _plane.Path($"circle {circles}", Circle(centreX, centreY, _xs[tri[0]], _ys[tri[0]]), closed: true, state: "rejected");
                circles++;
            }
        }

        // The hole's edge: edges of bad triangles that no other bad triangle shares. A shared
        // edge is inside the hole, and goes.
        var boundary = new List<(int U, int V)>();
        for (int i = 0; i < bad.Count; i++)
        {
            for (int k = 0; k < 3; k++)
            {
                int u = bad[i][k];
                int v = bad[i][(k + 1) % 3];
                bool shared = false;
                for (int j = 0; j < bad.Count; j++)
                {
                    if (j != i && HasEdge(bad[j], v, u))
                    {
                        shared = true;
                    }
                }
                if (!shared)
                {
                    boundary.Add((u, v));
                }
                else if (u < v)
                {
                    EraseEdge(u, v);
                }
            }
        }
        _triangles = kept;
        foreach ((int u, int v) in boundary)
        {
            _triangles.Add([u, v, p]);
            DrawEdge(p, u, "active");
            _fan.Add((p, u));
        }
        for (int k = 0; k < circles; k++)
        {
            _plane.Path($"circle {k}", []);
        }
        _plane.Mark(p, "visited");
        _t.Set("triangles", _triangles.Count);
    }

    /// <summary>Drop every triangle that uses a corner of the super-triangle: what is left is the triangulation.</summary>
    private void RemoveSuper()
    {
        foreach ((int u, int v) in _fan)
        {
            DrawEdge(u, v, null);
        }
        _fan.Clear();
        _t.Note("Drop every triangle that uses a corner of the huge triangle");
        var kept = new List<int[]>();
        foreach (int[] triangle in _triangles)
        {
            if (UsesSuper(triangle))
            {
                for (int k = 0; k < 3; k++)
                {
                    int u = triangle[k];
                    int v = triangle[(k + 1) % 3];
                    if (IsSuper(u) || IsSuper(v))
                    {
                        EraseEdge(u, v); // an edge between two points stays: it is on the hull
                    }
                }
            }
            else
            {
                kept.Add(triangle);
            }
        }
        _triangles = kept;
        _t.Set("triangles", _triangles.Count);
        _plane.MarkAll(Enumerable.Range(0, _n).ToList(), "done");
    }

    // -- Voronoi -------------------------------------------------------------------

    /// <summary>
    /// Each triangle's circumcentre is a Voronoi vertex. Join the centres of triangles that
    /// share an edge; an edge on the hull gets a ray outwards instead.
    /// </summary>
    public void Voronoi()
    {
        _t.Note("The Voronoi diagram: join the circumcentres of every two triangles that share an edge");
        var centres = new List<(double X, double Y)>();
        foreach (int[] tri in _triangles)
        {
            var centre = Circumcentre(_xs[tri[0]], _ys[tri[0]], _xs[tri[1]], _ys[tri[1]], _xs[tri[2]], _ys[tri[2]]);
            centres.Add(centre);
            var (x, y) = centre;
            if (_plane.XMin <= x && x <= _plane.XMax && _plane.YMin <= y && y <= _plane.YMax)
            {
                _plane.Add(x, y, null, "diamond");
            }
        }
        int rays = 0;
        for (int i = 0; i < _triangles.Count; i++)
        {
            int[] triangle = _triangles[i];
            for (int k = 0; k < 3; k++)
            {
                int u = triangle[k];
                int v = triangle[(k + 1) % 3];
                int neighbour = -1;
                for (int j = 0; j < _triangles.Count; j++)
                {
                    if (HasEdge(_triangles[j], v, u))
                    {
                        neighbour = j;
                    }
                }
                if (neighbour > i)
                {
                    _plane.Path($"voronoi {i} {neighbour}", [centres[i], centres[neighbour]], state: "path");
                }
                else if (neighbour < 0)
                {
                    // A hull edge: the cell boundary runs out to the right of u -> v, for ever.
                    double outX = centres[i].X + 100.0 * (_ys[v] - _ys[u]);
                    double outY = centres[i].Y - 100.0 * (_xs[v] - _xs[u]);
                    _plane.Path($"ray {rays}", [centres[i], (outX, outY)], state: "path");
                    rays++;
                }
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var xs = new List<long>();
        var ys = new List<long>();
        foreach (JsonElement p in input.GetProperty("points").EnumerateArray())
        {
            xs.Add(p[0].GetInt64());
            ys.Add(p[1].GetInt64());
        }
        for (int i = 0; i < xs.Count; i++)
        {
            plane.Add(xs[i], ys[i], Name(i));
        }
        var delaunay = new VoronoiAndDelaunay(t, plane, xs, ys);
        delaunay.Triangulate();
        delaunay.Voronoi();
    }
}
