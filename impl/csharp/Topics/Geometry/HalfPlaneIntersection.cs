// Half-plane intersection: the region on the left of every one of n directed lines, in O(n log n).
//
// Sort the lines by direction. Then go through them in that order, keeping a deque of the lines
// that still bound the region. A new line can make the corner at either end of the deque
// infeasible: pop that end, and repeat. Finally trim the ends against each other. The corners
// between neighbouring lines in the deque are the corners of the region.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class HalfPlaneIntersection
{
    private const double Eps = 1e-9; // how far outside a half-plane a point must be to count as outside it

    /// <summary>The points to the left of the directed line through (px, py) with direction (dx, dy).</summary>
    public sealed record HalfPlane(string Name, double Px, double Py, double Dx, double Dy)
    {
        /// <summary>Is (x, y) strictly to the right of the line?</summary>
        public bool Outside(double x, double y) => Dx * (y - Py) - Dy * (x - Px) < -Eps;

        public bool Outside((double X, double Y) p) => Outside(p.X, p.Y);
    }

    /// <summary>Does the direction point into the upper half (angles from 0 up to, not including, 180 degrees)?</summary>
    private static bool Upper(HalfPlane h) => h.Dy > 0 || (h.Dy == 0 && h.Dx > 0);

    /// <summary>Order by the angle of the direction, counter-clockwise from the positive x axis, without computing it.</summary>
    private static int ByDirection(HalfPlane a, HalfPlane b)
    {
        if (Upper(a) != Upper(b))
        {
            return Upper(a) ? -1 : 1;
        }
        double turn = a.Dx * b.Dy - a.Dy * b.Dx;
        if (turn != 0)
        {
            return turn > 0 ? -1 : 1;
        }
        return 0;
    }

    /// <summary>Where the two lines cross. They must not be parallel.</summary>
    private static (double X, double Y) Meet(HalfPlane a, HalfPlane b)
    {
        double t = ((b.Px - a.Px) * b.Dy - (b.Py - a.Py) * b.Dx) / (a.Dx * b.Dy - a.Dy * b.Dx);
        return (a.Px + t * a.Dx, a.Py + t * a.Dy);
    }

    private static bool Parallel(HalfPlane a, HalfPlane b) => a.Dx * b.Dy - a.Dy * b.Dx == 0;

    /// <summary>Two points far along the line either way, so that the drawing, clipped to the plane, crosses it.</summary>
    private static List<(double X, double Y)> LineEnds(TracedPlane plane, HalfPlane h)
    {
        double span = plane.XMax - plane.XMin + plane.YMax - plane.YMin;
        double reach = span / Math.Max(Math.Abs(h.Dx), Math.Abs(h.Dy));
        return [(h.Px - reach * h.Dx, h.Py - reach * h.Dy), (h.Px + reach * h.Dx, h.Py + reach * h.Dy)];
    }

    /// <summary>Draw the corners between neighbouring lines in the deque: the boundary of the region so far.</summary>
    private static void ShowChain(TracedPlane plane, List<HalfPlane> deque, bool closed)
    {
        var corners = new List<(double X, double Y)>();
        for (int k = 0; k + 1 < deque.Count; k++)
        {
            corners.Add(Meet(deque[k], deque[k + 1]));
        }
        if (closed)
        {
            corners.Add(Meet(deque[^1], deque[0]));
        }
        plane.Path("region", corners, closed: closed, state: closed ? "done" : "active");
    }

    /// <summary>The area of a polygon whose corners run counter-clockwise (the shoelace formula).</summary>
    private static double Area(List<(double X, double Y)> corners)
    {
        double twice = 0.0;
        for (int k = 0; k < corners.Count; k++)
        {
            var (x0, y0) = corners[k];
            var (x1, y1) = corners[(k + 1) % corners.Count];
            twice += x0 * y1 - x1 * y0;
        }
        return twice / 2.0;
    }

    /// <summary>Report the corners and the area of the region.</summary>
    private static List<(double X, double Y)> Finish(TracedPlane plane, Tracer t, List<(double X, double Y)> corners)
    {
        if (corners.Count == 0)
        {
            plane.Path("region", []);
        }
        t.Set("corners", corners.Count);
        t.Set("area", Area(corners));
        return corners;
    }

    /// <summary>A line no longer bounds the region: grey it out.</summary>
    private static void Drop(TracedPlane plane, HalfPlane h) => plane.Path(h.Name, LineEnds(plane, h), state: "rejected");

    private static void PopBack(TracedPlane plane, TracedText text, List<HalfPlane> deque)
    {
        HalfPlane last = deque[^1];
        deque.RemoveAt(deque.Count - 1);
        Drop(plane, last);
        text.Remove(deque.Count);
    }

    private static void PopFront(TracedPlane plane, TracedText text, List<HalfPlane> deque)
    {
        HalfPlane first = deque[0];
        deque.RemoveAt(0);
        Drop(plane, first);
        text.Remove(0);
    }

    /// <summary>Return the corners of the region inside every half-plane, counter-clockwise; empty if there is none.</summary>
    public static List<(double X, double Y)> Intersect(TracedPlane plane, TracedText text, Tracer t, List<HalfPlane> lines)
    {
        var order = Enumerable.Range(0, lines.Count).ToList();
        order.Sort((i, j) =>
        {
            int c = ByDirection(lines[i], lines[j]);
            return c != 0 ? c : i.CompareTo(j);
        });
        var deque = new List<HalfPlane>();
        foreach (int i in order)
        {
            HalfPlane h = lines[i];
            plane.Path(h.Name, LineEnds(plane, h), state: "pivot");
            // A corner at either end of the deque that lies outside the new half-plane is cut off.
            while (deque.Count >= 2 && h.Outside(Meet(deque[^1], deque[^2])))
            {
                PopBack(plane, text, deque);
                ShowChain(plane, deque, false);
            }
            while (deque.Count >= 2 && h.Outside(Meet(deque[0], deque[1])))
            {
                PopFront(plane, text, deque);
                ShowChain(plane, deque, false);
            }
            if (deque.Count > 0 && Parallel(h, deque[^1]))
            {
                if (h.Dx * deque[^1].Dx + h.Dy * deque[^1].Dy < 0)
                {
                    t.Note($"{h.Name} faces {deque[^1].Name} with nothing between them: the region is empty");
                    return Finish(plane, t, []);
                }
                if (!h.Outside(deque[^1].Px, deque[^1].Py))
                {
                    Drop(plane, h); // the same direction, but further out: it adds nothing
                    continue;
                }
                PopBack(plane, text, deque); // the same direction, further in: it replaces the last line
            }
            deque.Add(h);
            text.Append(h.Name);
            plane.Path(h.Name, LineEnds(plane, h), state: "active");
            ShowChain(plane, deque, false);
        }

        // The two ends can still cut each other off.
        while (deque.Count >= 3 && deque[0].Outside(Meet(deque[^1], deque[^2])))
        {
            PopBack(plane, text, deque);
            ShowChain(plane, deque, false);
        }
        while (deque.Count >= 3 && deque[^1].Outside(Meet(deque[0], deque[1])))
        {
            PopFront(plane, text, deque);
            ShowChain(plane, deque, false);
        }
        if (deque.Count < 3 || Parallel(deque[^1], deque[0]))
        {
            t.Note("Too few lines are left to close a region: it is empty");
            return Finish(plane, t, []);
        }
        var corners = new List<(double X, double Y)>();
        for (int k = 0; k < deque.Count; k++)
        {
            corners.Add(Meet(deque[k], deque[(k + 1) % deque.Count]));
        }
        if (Area(corners) <= Eps)
        {
            // The sweep assumes the answer has some area; when the lines only touch, what is left is a sliver of nothing.
            t.Note("The lines leave at most a point or a segment: no region");
            return Finish(plane, t, []);
        }
        ShowChain(plane, deque, true);
        return Finish(plane, t, corners);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Line being added");
        t.Legend("active", "Line in the deque");
        t.Legend("rejected", "Line dropped");
        t.Legend("done", "Region");
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var lines = new List<HalfPlane>();
        int k = 0;
        foreach (JsonElement line in input.GetProperty("lines").EnumerateArray())
        {
            double x0 = line[0].GetDouble(), y0 = line[1].GetDouble(), x1 = line[2].GetDouble(), y1 = line[3].GetDouble();
            var h = new HalfPlane(((char)('A' + k)).ToString(), x0, y0, x1 - x0, y1 - y0);
            lines.Add(h);
            plane.Path(h.Name, LineEnds(plane, h));
            plane.Add((x0 + x1) / 2.0, (y0 + y1) / 2.0, h.Name);
            k++;
        }
        // The four sides of the plane, counter-clockwise, keep the region bounded.
        double xMin = plane.XMin, xMax = plane.XMax, yMin = plane.YMin, yMax = plane.YMax;
        lines.Add(new HalfPlane("s", xMin, yMin, 1.0, 0.0));
        lines.Add(new HalfPlane("e", xMax, yMin, 0.0, 1.0));
        lines.Add(new HalfPlane("n", xMax, yMax, -1.0, 0.0));
        lines.Add(new HalfPlane("w", xMin, yMax, 0.0, -1.0));
        TracedText text = t.Text("deque", "");
        Intersect(plane, text, t, lines);
    }
}
