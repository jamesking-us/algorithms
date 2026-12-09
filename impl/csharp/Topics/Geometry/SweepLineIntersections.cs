// Bentley-Ottmann: every crossing among line segments, found by sweeping a vertical line from left to right.
//
// Everything is exact. Endpoints are whole numbers, and a crossing's x is kept as a fraction
// num / den, so events are ordered by cross-multiplying integers. Floating point is used only
// to tell the plane where to draw.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

/// <summary>
/// Segments in general position: none vertical, no shared endpoints, no endpoint on another
/// segment, no three through one point, and no two events at the same x.
/// </summary>
public sealed class SweepLineIntersections(Tracer t, TracedPlane plane, List<long[]> segments)
{
    private enum Kind { Left, Crossing, Right }

    /// <summary>Something happens where the sweep line reaches x = num / den (den &gt; 0).</summary>
    /// <param name="A">The segment; for a crossing, the one that is lower just before it.</param>
    /// <param name="B">For a crossing, the one that is higher just before it.</param>
    /// <param name="Point">The point in the plane that marks it.</param>
    private sealed record Event(long Num, long Den, Kind Kind, int A, int B, int Point);

    private readonly Tracer _t = t;
    private readonly List<long[]> _seg = segments; // x1, y1, x2, y2 with x1 < x2
    private readonly List<int> _status = []; // the segments the sweep line cuts, from bottom to top
    private readonly List<Event> _events = []; // in increasing x: the sweep takes the first
    private readonly bool[,] _known = new bool[segments.Count, segments.Count]; // crossings already scheduled
    private readonly List<(int A, int B)> _crossings = [];
    private int _tested;

    public int Tested => _tested;

    /// <summary>Segment names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>Positive when a -> b -> c turns left, negative when it turns right.</summary>
    private static long Orient(long ax, long ay, long bx, long by, long cx, long cy) =>
        (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);

    // -- exact comparisons ------------------------------------------------------------

    /// <summary>Is segment s below segment u where the sweep line is, at x = num / den?</summary>
    private bool Lower(int s, int u, long num, long den)
    {
        // On segment s, y = y1 + (x - x1) * dy / dx = (y1 * dx * den + (num - x1 * den) * dy) / (dx * den).
        long[] g = _seg[s];
        long sNum = g[1] * (g[2] - g[0]) * den + (num - g[0] * den) * (g[3] - g[1]);
        long sDen = (g[2] - g[0]) * den;
        long[] h = _seg[u];
        long uNum = h[1] * (h[2] - h[0]) * den + (num - h[0] * den) * (h[3] - h[1]);
        long uDen = (h[2] - h[0]) * den;
        return sNum * uDen < uNum * sDen;
    }

    /// <summary>Put an event into the queue, keeping it ordered by x.</summary>
    private void Schedule(Event e)
    {
        int i = _events.Count;
        while (i > 0 && e.Num * _events[i - 1].Den < _events[i - 1].Num * e.Den)
        {
            i--;
        }
        _events.Insert(i, e);
    }

    // -- the sweep --------------------------------------------------------------------

    public List<(int A, int B)> Sweep(List<int> leftPoints, List<int> rightPoints)
    {
        for (int s = 0; s < _seg.Count; s++)
        {
            Schedule(new Event(_seg[s][0], 1, Kind.Left, s, -1, leftPoints[s]));
            Schedule(new Event(_seg[s][2], 1, Kind.Right, s, -1, rightPoints[s]));
        }
        while (_events.Count > 0)
        {
            Event e = _events[0];
            _events.RemoveAt(0);
            double x = (double)e.Num / e.Den;
            plane.Path("sweep", [(x, plane.YMin), (x, plane.YMax)], state: "pivot");
            if (e.Kind == Kind.Left)
            {
                Arrive(e);
            }
            else if (e.Kind == Kind.Right)
            {
                Leave(e);
            }
            else
            {
                Cross(e);
            }
        }
        plane.Path("sweep", []);
        return _crossings;
    }

    /// <summary>A segment starts: put it in its place in the status and test it against its two new neighbours.</summary>
    private void Arrive(Event e)
    {
        int s = e.A;
        plane.Mark(e.Point, "visited");
        int i = 0;
        while (i < _status.Count && Lower(_status[i], s, e.Num, e.Den))
        {
            i++;
        }
        _status.Insert(i, s);
        Draw(s, "active");
        ShowStatus();
        if (i > 0)
        {
            Test(_status[i - 1], s, e);
        }
        if (i + 1 < _status.Count)
        {
            Test(s, _status[i + 1], e);
        }
    }

    /// <summary>A segment ends: its two neighbours become neighbours of each other, so test them.</summary>
    private void Leave(Event e)
    {
        int s = e.A;
        plane.Mark(e.Point, "visited");
        int i = _status.IndexOf(s);
        _status.RemoveAt(i);
        Draw(s, "done");
        ShowStatus();
        if (0 < i && i < _status.Count)
        {
            Test(_status[i - 1], _status[i], e);
        }
    }

    /// <summary>Two neighbours cross: report it, swap them, and test each against its new neighbour.</summary>
    private void Cross(Event e)
    {
        int a = e.A, b = e.B;
        plane.Mark(e.Point, "path");
        _crossings.Add((a, b));
        _t.Set("crossings", _crossings.Count);
        int i = _status.IndexOf(a);
        _status[i] = b;
        _status[i + 1] = a;
        ShowStatus();
        if (i > 0)
        {
            Test(_status[i - 1], b, e);
        }
        if (i + 2 < _status.Count)
        {
            Test(a, _status[i + 2], e);
        }
    }

    /// <summary>Segments s (below) and u (above) have just become neighbours. Do they cross ahead of the sweep?</summary>
    private void Test(int s, int u, Event now)
    {
        _tested++;
        _t.Set("pairs tested", _tested);
        Draw(s, "frontier");
        Draw(u, "frontier");
        long ax = _seg[s][0], ay = _seg[s][1], bx = _seg[s][2], by = _seg[s][3];
        long cx = _seg[u][0], cy = _seg[u][1], dx = _seg[u][2], dy = _seg[u][3];
        // They cross when each segment's ends lie on opposite sides of the other one.
        bool crossing = (Orient(ax, ay, bx, by, cx, cy) > 0) != (Orient(ax, ay, bx, by, dx, dy) > 0)
            && (Orient(cx, cy, dx, dy, ax, ay) > 0) != (Orient(cx, cy, dx, dy, bx, by) > 0);
        if (crossing && !_known[s, u])
        {
            // The crossing is at (ax, ay) + t (bx - ax, by - ay) with t = cross(c - a, d - c) / cross(b - a, d - c).
            long den = (bx - ax) * (dy - cy) - (by - ay) * (dx - cx);
            long tNum = (cx - ax) * (dy - cy) - (cy - ay) * (dx - cx);
            long xNum = ax * den + (bx - ax) * tNum;
            long yNum = ay * den + (by - ay) * tNum;
            if (den < 0)
            {
                (den, xNum, yNum) = (-den, -xNum, -yNum);
            }
            // Only a crossing to the right of the sweep line is news: those to the left are done.
            if (xNum * now.Den > now.Num * den)
            {
                _known[s, u] = _known[u, s] = true;
                int point = plane.Add((double)xNum / den, (double)yNum / den, null, "diamond");
                plane.Mark(point, "frontier");
                Schedule(new Event(xNum, den, Kind.Crossing, s, u, point));
            }
        }
        Draw(s, "active");
        Draw(u, "active");
    }

    // -- drawing ----------------------------------------------------------------------

    public void Draw(int s, string? state)
    {
        long[] g = _seg[s];
        plane.Path(Name(s), [(g[0], g[1]), (g[2], g[3])], state: state);
    }

    private void ShowStatus() =>
        _t.Set("status", _status.Count > 0 ? string.Join(", ", _status.Select(Name)) : "empty");

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var segments = new List<long[]>();
        foreach (JsonElement g in input.GetProperty("segments").EnumerateArray())
        {
            long x1 = g[0].GetInt64(), y1 = g[1].GetInt64(), x2 = g[2].GetInt64(), y2 = g[3].GetInt64();
            segments.Add(x1 < x2 ? [x1, y1, x2, y2] : [x2, y2, x1, y1]);
        }
        var leftPoints = new List<int>();
        var rightPoints = new List<int>();
        for (int s = 0; s < segments.Count; s++)
        {
            leftPoints.Add(plane.Add(segments[s][0], segments[s][1], Name(s)));
            rightPoints.Add(plane.Add(segments[s][2], segments[s][3]));
        }
        var sweep = new SweepLineIntersections(t, plane, segments);
        for (int s = 0; s < segments.Count; s++)
        {
            sweep.Draw(s, null);
        }
        t.Set("brute force", segments.Count * (segments.Count - 1) / 2);
        t.Set("pairs tested", 0);
        t.Set("crossings", 0);
        sweep.Sweep(leftPoints, rightPoints);
    }
}
