// Recursive fractals: shapes drawn by replacing each piece with smaller copies of the whole, down to a set depth.
//
// The Koch curve replaces a segment with four segments a third as long, the middle two bent out at
// 60 degrees. The Sierpinski triangle replaces a triangle with the three corner triangles of half the
// size. The H-tree draws an H and then a half-size H on each of its four tips.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

/// <summary>Draws one fractal on a plane; t.Enter shows the depth of each call.</summary>
public sealed class FractalDrawer(TracedPlane plane, Tracer t)
{
    /// <summary>60 degrees.</summary>
    public const double ThirdTurn = Fmath.Pi / 3;

    /// <summary>The smallest pieces drawn so far.</summary>
    public int Pieces { get; private set; }

    /// <summary>Draw a Koch curve from (x, y) heading at angle; return where it ends.</summary>
    public (double X, double Y) Koch(double x, double y, double angle, double length, int depth)
    {
        t.Enter("koch", [("depth", depth)]);
        if (depth == 0)
        {
            // A plain segment: walk length in the direction of angle.
            double endX = x + length * Fmath.Cos(angle);
            double endY = y + length * Fmath.Sin(angle);
            plane.Extend("curve", endX, endY);
            Pieces++;
            t.Set("segments", Pieces);
            t.Exit();
            return (endX, endY);
        }
        double part = length / 3;
        // Straight, turn left 60, turn right 120, turn left 60: four copies a third the size.
        (x, y) = Koch(x, y, angle, part, depth - 1);
        (x, y) = Koch(x, y, angle + ThirdTurn, part, depth - 1);
        (x, y) = Koch(x, y, angle - ThirdTurn, part, depth - 1);
        (x, y) = Koch(x, y, angle, part, depth - 1);
        t.Exit();
        return (x, y);
    }

    /// <summary>Draw the Sierpinski triangle inside the triangle with these three corners.</summary>
    public void Sierpinski((double X, double Y)[] corners, int depth)
    {
        t.Enter("sierpinski", [("depth", depth)]);
        if (depth == 0)
        {
            Pieces++;
            plane.Path($"triangle {Pieces}", corners, closed: true, state: "path");
            t.Set("triangles", Pieces);
            t.Exit();
            return;
        }
        plane.Path("splitting", corners, closed: true, state: "active");
        var (ax, ay) = corners[0];
        var (bx, by) = corners[1];
        var (cx, cy) = corners[2];
        var ab = ((ax + bx) / 2, (ay + by) / 2);
        var bc = ((bx + cx) / 2, (by + cy) / 2);
        var ca = ((cx + ax) / 2, (cy + ay) / 2);
        // Keep the three corner triangles; the middle one, upside down, is left empty.
        Sierpinski([(ax, ay), ab, ca], depth - 1);
        Sierpinski([ab, (bx, by), bc], depth - 1);
        Sierpinski([ca, bc, (cx, cy)], depth - 1);
        t.Exit();
    }

    /// <summary>Draw an H centred on (x, y), size wide and tall, then a smaller H-tree on each of its four tips.</summary>
    public void HTree(double x, double y, double size, int depth)
    {
        t.Enter("h_tree", [("depth", depth)]);
        double half = size / 2;
        double west = x - half;
        double east = x + half;
        double north = y + half;
        double south = y - half;
        Pieces++;
        // One stroke: down the left bar, across the middle, up the right bar.
        plane.Path($"H {Pieces}", [(west, north), (west, south), (west, y), (east, y), (east, north), (east, south)],
            state: depth == 0 ? "path" : "tree");
        t.Set("H shapes", Pieces);
        if (depth > 0)
        {
            foreach (var (tipX, tipY) in new[] { (west, north), (west, south), (east, north), (east, south) })
            {
                HTree(tipX, tipY, half, depth - 1);
            }
        }
        t.Exit();
    }
}

public static class RecursiveFractals
{
    /// <summary>Draw the named fractal at this depth, centred on the plane, and return how many smallest pieces it has.</summary>
    public static int Draw(TracedPlane plane, Tracer t, string shape, int depth)
    {
        var fractals = new FractalDrawer(plane, t);
        double width = plane.XMax - plane.XMin;
        double middleX = plane.XMin + width / 2;
        double middleY = plane.YMin + (plane.YMax - plane.YMin) / 2;
        double rise = Fmath.Sin(FractalDrawer.ThirdTurn); // the height of an equilateral triangle with sides of 1
        if (shape == "koch")
        {
            double size = width * 8 / 10;
            double x = middleX - size / 2;
            double y = middleY - size * rise / 6; // the bump in the middle stands size * rise / 3 high
            plane.Extend("curve", x, y);
            fractals.Koch(x, y, 0.0, size, depth);
        }
        else if (shape == "snowflake")
        {
            // Three Koch curves round a triangle that points down, taken clockwise so that every bump points out.
            double size = width * 7 / 10;
            double x = middleX - size / 2;
            double y = middleY + size * rise / 3;
            plane.Extend("curve", x, y);
            (x, y) = fractals.Koch(x, y, 0.0, size, depth);
            (x, y) = fractals.Koch(x, y, -2 * FractalDrawer.ThirdTurn, size, depth);
            fractals.Koch(x, y, 2 * FractalDrawer.ThirdTurn, size, depth);
        }
        else if (shape == "sierpinski")
        {
            double size = width * 8 / 10;
            double left = middleX - size / 2;
            double bottom = middleY - size * rise / 2;
            fractals.Sierpinski([(left, bottom), (left + size, bottom), (middleX, bottom + size * rise)], depth);
            plane.Path("splitting", []);
        }
        else
        {
            fractals.HTree(middleX, middleY, width * 45 / 100, depth);
        }
        return fractals.Pieces;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        Draw(plane, t, input.GetProperty("shape").GetString()!, input.GetProperty("depth").GetInt32());
    }
}
