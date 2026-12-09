// Sutherland-Hodgman polygon clipping: cut a polygon down to the part inside a convex window.
//
// Clip against one edge of the window at a time. Each pass walks round the polygon and keeps the
// part on the inner side of that one line: a vertex inside is kept, and where an edge crosses the
// line a new vertex is made at the crossing. The output of one pass is the input of the next.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class SutherlandHodgmanClipping
{
    private const double Far = 100.0; // how far to extend a window edge each way, to draw the whole line it lies on

    /// <summary>Positive when p is left of the directed line a -> b, negative when right, zero when on it.</summary>
    public static double Cross(double ax, double ay, double bx, double by, double px, double py) =>
        (bx - ax) * (py - ay) - (by - ay) * (px - ax);

    /// <summary>The polygon's vertices by name, for the variables panel.</summary>
    private static string Names(List<string> labels, List<int> polygon) =>
        polygon.Count > 0 ? string.Join(" ", polygon.Select(p => labels[p])) : "(empty)";

    private static IEnumerable<(double X, double Y)> Positions(TracedPlane plane, List<int> polygon) =>
        polygon.Select(p => (plane.X(p), plane.Y(p))).ToList();

    /// <summary>Add point p to the end of this pass's output, and to the line drawn through it.</summary>
    private static void Keep(TracedPlane plane, Tracer t, List<string> labels, List<int> output, int p)
    {
        output.Add(p);
        if (output.Count == 1)
        {
            plane.Path("output", [(plane.X(p), plane.Y(p))], state: "tree");
        }
        else
        {
            plane.Extend("output", plane.X(p), plane.Y(p));
        }
        t.Set("output", Names(labels, output));
    }

    /// <summary>
    /// Keep the part of the polygon left of the line a -> b. Returns the new polygon's vertices.
    /// <paramref name="labels"/> names every point so far; the first <paramref name="corners"/> are the
    /// polygon's own corners and the rest are crossings, numbered from 1.
    /// </summary>
    private static List<int> ClipPass(TracedPlane plane, Tracer t, List<string> labels, int corners, List<int> polygon,
        double ax, double ay, double bx, double by)
    {
        var output = new List<int>();
        int s = polygon[^1];
        foreach (int e in polygon)
        {
            plane.Pair(s, e);
            double sSide = Cross(ax, ay, bx, by, plane.X(s), plane.Y(s));
            double eSide = Cross(ax, ay, bx, by, plane.X(e), plane.Y(e));
            if ((sSide >= 0) != (eSide >= 0))
            {
                // The edge s -> e crosses the line: make a vertex where it does.
                double x = plane.X(s) + (plane.X(e) - plane.X(s)) * sSide / (sSide - eSide);
                double y = plane.Y(s) + (plane.Y(e) - plane.Y(s)) * sSide / (sSide - eSide);
                labels.Add((labels.Count - corners + 1).ToString(System.Globalization.CultureInfo.InvariantCulture));
                int crossing = plane.Add(x, y, labels[^1], "diamond");
                Keep(plane, t, labels, output, crossing);
            }
            if (eSide >= 0) // e is inside, or on the line: keep it
            {
                plane.Mark(e, "done");
                Keep(plane, t, labels, output, e);
            }
            else
            {
                plane.Mark(e, "rejected");
            }
            s = e;
        }
        return output;
    }

    /// <summary>Clip the polygon against each edge of the convex window, given counter-clockwise. Returns what is left.</summary>
    public static List<int> Clip(TracedPlane plane, Tracer t, List<string> labels, List<int> polygon,
        List<(double X, double Y)> window)
    {
        int corners = labels.Count;
        for (int i = 0; i < window.Count; i++)
        {
            var (ax, ay) = window[i];
            var (bx, by) = window[(i + 1) % window.Count];
            var farA = (ax - Far * (bx - ax), ay - Far * (by - ay));
            var farB = (bx + Far * (bx - ax), by + Far * (by - ay));
            plane.Path("clip line", [farA, farB], state: "pivot");
            t.Set("input", Names(labels, polygon));
            t.Set("output", Names(labels, []));
            polygon = ClipPass(plane, t, labels, corners, polygon, ax, ay, bx, by);
            plane.Path("output", []);
            if (polygon.Count == 0)
            {
                plane.Path("polygon", []);
                t.Note("Nothing is left: the polygon and the window do not overlap.");
                break;
            }
            plane.Path("polygon", Positions(plane, polygon), closed: true, state: "active");
        }
        plane.Path("clip line", []);
        if (polygon.Count > 0)
        {
            plane.Path("polygon", Positions(plane, polygon), closed: true, state: "done");
        }
        return polygon;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Window");
        t.Legend("pivot", "Clip line");
        t.Legend("active", "Polygon");
        t.Legend("tree", "Output of this pass");
        t.Legend("done", "Inside");
        t.Legend("rejected", "Outside");
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var window = input.GetProperty("window").EnumerateArray().Select(c => (c[0].GetDouble(), c[1].GetDouble())).ToList();
        plane.Path("window", window, closed: true, state: "target");
        var labels = new List<string>();
        var polygon = new List<int>();
        foreach (JsonElement corner in input.GetProperty("polygon").EnumerateArray())
        {
            labels.Add(((char)('A' + labels.Count)).ToString());
            polygon.Add(plane.Add(corner[0].GetDouble(), corner[1].GetDouble(), labels[^1]));
        }
        plane.Path("polygon", Positions(plane, polygon), closed: true, state: "active");
        Clip(plane, t, labels, polygon, window);
    }
}
