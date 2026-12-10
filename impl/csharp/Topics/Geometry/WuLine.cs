// Xiaolin Wu's line: an anti-aliased line that lights two pixels in every column, in proportion.
//
// Step one pixel at a time along the axis the line covers more of, as Bresenham does. In each
// column the true line passes between two pixels; light both, each with the share of the line
// that is nearer to it. The fractional part of the line's height decides the split.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class WuLine
{
    /// <summary>
    /// Add `coverage` of ink to pixel (x, y). y grows upward, so row 0 is the top. Ink already there
    /// (from another line) is kept: the new ink covers the share of the pixel that is still blank, so a
    /// pixel never gets brighter than 1.
    /// </summary>
    private static void Plot(TracedGrid wu, int x, int y, double coverage)
    {
        int r = wu.Rows - 1 - y;
        if (coverage <= 0.0 || r < 0 || r >= wu.Rows || x < 0 || x >= wu.Cols)
        {
            return;
        }
        double old = wu.GetReal(r, x);
        double brightness = old + coverage - old * coverage;
        wu.SetReal(r, x, brightness);
        wu.Mark(r, x, brightness >= 0.5 ? "done" : "visited");
    }

    /// <summary>Draw the line from (x0, y0) to (x1, y1) into `wu`, and the one-pixel-per-column line into `jagged`.</summary>
    public static void Draw(TracedGrid wu, TracedGrid jagged, Tracer t, int x0, int y0, int x1, int y1)
    {
        // Walk along the longer axis, left to right. A steep line is drawn with x and y swapped.
        bool steep = Math.Abs(y1 - y0) > Math.Abs(x1 - x0);
        if (steep)
        {
            (x0, y0, x1, y1) = (y0, x0, y1, x1);
        }
        if (x0 > x1)
        {
            (x0, y0, x1, y1) = (x1, y1, x0, y0);
        }
        int dx = x1 - x0;
        int dy = y1 - y0;
        t.Set("gradient", dx != 0 ? (double)dy / dx : 0.0);

        for (int x = x0; x <= x1; x++)
        {
            // Where the true line crosses this column. The product is a whole number, so the end lands exactly.
            double y = dx != 0 ? y0 + (double)(dy * (x - x0)) / dx : y0;
            int below = (int)Math.Floor(y);
            double fraction = y - below;
            t.Set("y", y);
            // The pixel below gets the share the line is far from the one above, and vice versa.
            Plot(wu, steep ? below : x, steep ? x : below, 1.0 - fraction);
            Plot(wu, steep ? below + 1 : x, steep ? x : below + 1, fraction);
            // Bresenham lights only the nearer of the two pixels, at full brightness.
            int nearest = fraction > 0.5 ? below + 1 : below;
            int a = steep ? nearest : x;
            int b = steep ? x : nearest;
            int r = jagged.Rows - 1 - b;
            jagged.Set(r, a, 1);
            jagged.Mark(r, a, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Half covered or more");
        t.Legend("visited", "Less than half covered");
        int width = input.GetProperty("width").GetInt32();
        int height = input.GetProperty("height").GetInt32();
        var rows = Enumerable.Range(0, height).Select(k => (height - 1 - k).ToString()).ToList();
        var cols = Enumerable.Range(0, width).Select(x => x.ToString()).ToList();
        TracedGrid wu = t.Table("anti-aliased", rows, cols);
        TracedGrid jagged = t.Table("one pixel per column", rows, cols);
        foreach (JsonElement line in input.GetProperty("lines").EnumerateArray())
        {
            int x0 = line[0].GetInt32(), y0 = line[1].GetInt32(), x1 = line[2].GetInt32(), y1 = line[3].GetInt32();
            t.Note($"Draw a line from ({x0}, {y0}) to ({x1}, {y1})");
            Draw(wu, jagged, t, x0, y0, x1, y1);
        }
    }
}
