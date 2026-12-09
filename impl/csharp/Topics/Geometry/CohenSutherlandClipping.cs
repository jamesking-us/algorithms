// Cohen-Sutherland line clipping: cut a segment down to the part inside a rectangle.
//
// Each end gets a four-bit outcode saying which of the rectangle's four lines it lies beyond.
// Two zero codes mean the whole segment is inside; a bit the two codes share means both ends are
// beyond the same line, so the whole segment is outside. Otherwise move one outside end to where
// the segment crosses one of the lines it is beyond, and look at the codes again.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class CohenSutherlandClipping
{
    private const int Top = 8, Bottom = 4, Right = 2, Left = 1;
    private static readonly int[] Bits = [Top, Bottom, Right, Left];
    private static readonly string[] Edges = ["top", "bottom", "right", "left"];

    public readonly record struct Window(double XMin, double YMin, double XMax, double YMax);

    /// <summary>Which of the window's four lines the point (x, y) is beyond. A point on a line is not beyond it.</summary>
    public static int Outcode(Window w, double x, double y)
    {
        int code = 0;
        if (y > w.YMax)
        {
            code |= Top;
        }
        else if (y < w.YMin)
        {
            code |= Bottom;
        }
        if (x > w.XMax)
        {
            code |= Right;
        }
        else if (x < w.XMin)
        {
            code |= Left;
        }
        return code;
    }

    /// <summary>Write an outcode into its row of the table, one bit per column.</summary>
    private static void ShowCode(TracedGrid codes, int row, int code)
    {
        for (int c = 0; c < 4; c++)
        {
            codes.Set(row, c, (code & Bits[c]) != 0 ? 1 : 0);
        }
    }

    /// <summary>Clip segment k, between points p and q. Returns the part inside the window, or null if there is none.</summary>
    public static (double X0, double Y0, double X1, double Y1)? Clip(TracedPlane plane, TracedGrid codes, Tracer t, Window w,
        int p, int q, int k)
    {
        double x0 = plane.X(p), y0 = plane.Y(p), x1 = plane.X(q), y1 = plane.Y(q);
        double startX0 = x0, startY0 = y0, startX1 = x1, startY1 = y1;
        int code0 = Outcode(w, x0, y0);
        ShowCode(codes, 0, code0);
        int code1 = Outcode(w, x1, y1);
        ShowCode(codes, 1, code1);
        while (true)
        {
            if ((code0 | code1) == 0)
            {
                t.Note("Both outcodes are 0000: the whole segment is inside. Keep it.");
                plane.Path($"segment {k}", [(x0, y0), (x1, y1)], state: "done");
                plane.MarkAll([p, q], "done");
                return (x0, y0, x1, y1);
            }
            if ((code0 & code1) != 0)
            {
                t.Note("The outcodes share a bit: both ends are beyond the same line. Nothing is inside.");
                plane.Path($"segment {k}", [(x0, y0), (x1, y1)], state: "rejected");
                plane.MarkAll([p, q], "rejected");
                return null;
            }
            // At least one end is outside, and the segment may still cross the window: move that end
            // to where the segment crosses the first line its code says it is beyond.
            int row = code0 != 0 ? 0 : 1;
            int code = code0 != 0 ? code0 : code1;
            int column;
            double x, y;
            (double X, double Y)[] line;
            if ((code & Top) != 0)
            {
                column = 0;
                x = x0 + (x1 - x0) * (w.YMax - y0) / (y1 - y0);
                y = w.YMax;
                line = [(plane.XMin, w.YMax), (plane.XMax, w.YMax)];
            }
            else if ((code & Bottom) != 0)
            {
                column = 1;
                x = x0 + (x1 - x0) * (w.YMin - y0) / (y1 - y0);
                y = w.YMin;
                line = [(plane.XMin, w.YMin), (plane.XMax, w.YMin)];
            }
            else if ((code & Right) != 0)
            {
                column = 2;
                x = w.XMax;
                y = y0 + (y1 - y0) * (w.XMax - x0) / (x1 - x0);
                line = [(w.XMax, plane.YMin), (w.XMax, plane.YMax)];
            }
            else
            {
                column = 3;
                x = w.XMin;
                y = y0 + (y1 - y0) * (w.XMin - x0) / (x1 - x0);
                line = [(w.XMin, plane.YMin), (w.XMin, plane.YMax)];
            }
            t.Set("clip against", Edges[column]);
            codes.Mark(row, column, "pivot");
            plane.Path("clip line", line, state: "pivot");
            // Everything from the original end to the crossing is outside: grey it out, then move the end.
            if (row == 0)
            {
                plane.Path($"piece cut off at P{k}", [(startX0, startY0), (x, y)], state: "rejected");
                plane.Move(p, x, y);
                x0 = x;
                y0 = y;
                code0 = Outcode(w, x0, y0);
            }
            else
            {
                plane.Path($"piece cut off at Q{k}", [(startX1, startY1), (x, y)], state: "rejected");
                plane.Move(q, x, y);
                x1 = x;
                y1 = y;
                code1 = Outcode(w, x1, y1);
            }
            plane.Path($"segment {k}", [(x0, y0), (x1, y1)], state: "active");
            plane.Path("clip line", []);
            codes.Mark(row, column, "idle");
            ShowCode(codes, row, row == 0 ? code0 : code1);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Window");
        t.Legend("pivot", "Clip line");
        t.Legend("active", "Being clipped");
        t.Legend("done", "Kept");
        t.Legend("rejected", "Cut off");
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        JsonElement bounds = input.GetProperty("window");
        var w = new Window(bounds[0].GetDouble(), bounds[1].GetDouble(), bounds[2].GetDouble(), bounds[3].GetDouble());
        plane.Path("window", [(w.XMin, w.YMin), (w.XMax, w.YMin), (w.XMax, w.YMax), (w.XMin, w.YMax)], closed: true,
            state: "target");
        TracedGrid codes = t.Table("outcodes", ["P", "Q"], Edges);
        int k = 0;
        foreach (JsonElement segment in input.GetProperty("segments").EnumerateArray())
        {
            k++;
            int p = plane.Add(segment[0].GetDouble(), segment[1].GetDouble(), $"P{k}");
            int q = plane.Add(segment[2].GetDouble(), segment[3].GetDouble(), $"Q{k}");
            plane.Path($"segment {k}", [(plane.X(p), plane.Y(p)), (plane.X(q), plane.Y(q))], state: "active");
            Clip(plane, codes, t, w, p, q, k);
        }
    }
}
