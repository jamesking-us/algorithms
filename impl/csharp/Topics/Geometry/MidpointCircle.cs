// Midpoint circle: the pixels of a circle from one eighth of it, with integer arithmetic only.
//
// Start at the rightmost point and climb, one row per step, until the circle turns 45 degrees.
// In that eighth the circle moves left at most one column per row, so each step asks one
// question: is the point halfway between the two candidate columns inside the circle? An integer
// decision variable answers it, updated by additions alone. The circle's symmetry gives the other
// seven eighths for free.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class MidpointCircle
{
    /// <summary>Light pixel (x, y) if it is on the screen. y grows upward, so row 0 is the top.</summary>
    private static void Light(TracedGrid pixels, int x, int y, string state)
    {
        if (x >= 0 && x < pixels.Cols && y >= 0 && y < pixels.Rows)
        {
            pixels.Mark(pixels.Rows - 1 - y, x, state);
        }
    }

    /// <summary>Light the circle of the given radius around (cx, cy). Returns the offsets computed in the first eighth.</summary>
    public static List<(int X, int Y)> Draw(TracedGrid pixels, Tracer t, int cx, int cy, int radius)
    {
        int x = radius, y = 0;
        // d = x(x - 1) + (y + 1)^2 - r^2, kept up to date by additions. It is negative exactly when the
        // point halfway between columns x - 1 and x, one row up, is inside the circle.
        int d = 1 - radius;
        var eighth = new List<(int X, int Y)>();
        while (x >= y)
        {
            t.Set("d", d);
            // The seven mirror images: swap x and y, change their signs.
            foreach (var (mx, my) in new[] { (y, x), (-y, x), (-x, y), (-x, -y), (-y, -x), (y, -x), (x, -y) })
            {
                Light(pixels, cx + mx, cy + my, "done");
            }
            // The pixel the arithmetic chose, last, so that its colour wins where mirror images coincide.
            if (cx + x >= 0 && cx + x < pixels.Cols && cy + y >= 0 && cy + y < pixels.Rows)
            {
                pixels.Set(pixels.Rows - 1 - (cy + y), cx + x, d);
            }
            Light(pixels, cx + x, cy + y, "path");
            eighth.Add((x, y));
            y++;
            if (d < 0) // the midpoint is inside the circle: stay in this column
            {
                d += 2 * y + 1;
            }
            else // the midpoint is outside: move one column in
            {
                x--;
                d += 2 * (y - x) + 1;
            }
        }
        return eighth;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Computed");
        t.Legend("done", "Mirrored");
        int size = input.GetProperty("size").GetInt32();
        var rows = Enumerable.Range(0, size).Select(k => (size - 1 - k).ToString()).ToList();
        var cols = Enumerable.Range(0, size).Select(x => x.ToString()).ToList();
        TracedGrid pixels = t.Table("pixels", rows, cols);
        foreach (JsonElement circle in input.GetProperty("circles").EnumerateArray())
        {
            int cx = circle[0].GetInt32(), cy = circle[1].GetInt32(), radius = circle[2].GetInt32();
            t.Note(FormattableString.Invariant($"Draw a circle of radius {radius} around ({cx}, {cy})"));
            Draw(pixels, t, cx, cy, radius);
        }
    }
}
