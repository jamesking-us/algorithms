// Bresenham's line: the pixels nearest a straight line, found with integer additions only.
//
// Step one pixel at a time along the axis the line covers more of. An integer error term tracks
// how far the true line has drifted from the pixel being drawn; once the drift passes half a
// pixel, take one step along the other axis too. Everything is doubled so the half is an integer.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class BresenhamLine
{
    /// <summary>Light pixel (x, y) and write the error term into it. y grows upward, so row 0 is the top.</summary>
    private static void Light(TracedGrid pixels, bool[,] lit, int x, int y, int error)
    {
        int r = pixels.Rows - 1 - y;
        pixels.Set(r, x, error);
        pixels.Mark(r, x, lit[y, x] ? "path" : "done");
        lit[y, x] = true;
    }

    /// <summary>Light the pixels of the line from (x0, y0) to (x1, y1), in any of the eight octants. Returns them in order.</summary>
    public static List<(int X, int Y)> Bresenham(TracedGrid pixels, Tracer t, bool[,] lit, int x0, int y0, int x1, int y1)
    {
        int dx = Math.Abs(x1 - x0), dy = Math.Abs(y1 - y0);
        int sx = x1 >= x0 ? 1 : -1;
        int sy = y1 >= y0 ? 1 : -1;
        // The octant comes down to three choices: which axis is longer, and which way each one runs.
        bool steep = dy > dx;
        int major = steep ? dy : dx;
        int minor = steep ? dx : dy;
        t.Set("major axis", steep ? "y" : "x");
        t.Set("step", FormattableString.Invariant($"({sx}, {sy})"));
        int error = 2 * minor - major; // twice the drift past the half-pixel mark, measured in units of 1 / major
        int x = x0, y = y0;
        var line = new List<(int X, int Y)>();
        for (int i = 0; i <= major; i++)
        {
            t.Set("error", error);
            Light(pixels, lit, x, y, error);
            line.Add((x, y));
            if (error > 0) // the line has drifted more than half a pixel: step along the minor axis as well
            {
                if (steep)
                {
                    x += sx;
                }
                else
                {
                    y += sy;
                }
                error -= 2 * major;
            }
            error += 2 * minor;
            if (steep)
            {
                y += sy;
            }
            else
            {
                x += sx;
            }
        }
        return line;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Lit");
        t.Legend("path", "Lit again");
        t.Legend("target", "End point");
        int width = input.GetProperty("width").GetInt32();
        int height = input.GetProperty("height").GetInt32();
        var rows = Enumerable.Range(0, height).Select(k => (height - 1 - k).ToString()).ToList();
        var cols = Enumerable.Range(0, width).Select(x => x.ToString()).ToList();
        TracedGrid pixels = t.Table("pixels", rows, cols);
        var lit = new bool[height, width];
        foreach (JsonElement line in input.GetProperty("lines").EnumerateArray())
        {
            int x0 = line[0].GetInt32(), y0 = line[1].GetInt32(), x1 = line[2].GetInt32(), y1 = line[3].GetInt32();
            t.Note($"Draw a line from ({x0}, {y0}) to ({x1}, {y1})");
            pixels.Mark(height - 1 - y1, x1, "target");
            Bresenham(pixels, t, lit, x0, y0, x1, y1);
        }
    }
}
