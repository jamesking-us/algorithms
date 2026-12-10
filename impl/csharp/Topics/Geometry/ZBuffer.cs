// Z-buffer rasterization: draw overlapping triangles in any order and let each pixel keep the nearest.
//
// Besides the colour of every pixel, keep its depth: how far away the surface drawn there is.
// To draw a triangle, find the pixels whose centres it covers and, for each one, work out the
// triangle's depth there. Paint the pixel only if that depth is nearer than the one stored.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class ZBuffer
{
    // The colour of each triangle in turn.
    private static readonly string[] States = ["frontier", "active", "tree", "pivot", "target"];

    /// <summary>Twice the signed area of the triangle a, b, p: positive when p is to the left of the line a -> b.</summary>
    private static double Edge(double ax, double ay, double bx, double by, double px, double py) =>
        (bx - ax) * (py - ay) - (by - ay) * (px - ax);

    /// <summary>Rasterize one triangle into the buffers. Returns how many pixels it painted and how many were hidden.</summary>
    public static (int Painted, int Hidden) DrawTriangle(TracedGrid depth, TracedGrid colour, Tracer t, string name,
        string state, double[][] corners)
    {
        double x0 = corners[0][0], y0 = corners[0][1], z0 = corners[0][2];
        double x1 = corners[1][0], y1 = corners[1][1], z1 = corners[1][2];
        double x2 = corners[2][0], y2 = corners[2][1], z2 = corners[2][2];
        double area = Edge(x0, y0, x1, y1, x2, y2);
        if (area < 0)
        {
            // Listed clockwise: swap two corners so that "inside" means left of every edge.
            (x1, y1, z1, x2, y2, z2) = (x2, y2, z2, x1, y1, z1);
            area = -area;
        }
        if (area == 0)
        {
            return (0, 0); // seen edge-on: it covers no area
        }
        int rows = depth.Rows, cols = depth.Cols;
        int left = Math.Max((int)Math.Min(x0, Math.Min(x1, x2)), 0);
        int right = Math.Min((int)Math.Max(x0, Math.Max(x1, x2)), cols - 1);
        int bottom = Math.Max((int)Math.Min(y0, Math.Min(y1, y2)), 0);
        int top = Math.Min((int)Math.Max(y0, Math.Max(y1, y2)), rows - 1);

        int painted = 0, hidden = 0;
        for (int py = top; py >= bottom; py--)
        {
            for (int px = left; px <= right; px++)
            {
                double cx = px + 0.5, cy = py + 0.5; // the pixel's centre
                double w0 = Edge(x1, y1, x2, y2, cx, cy);
                double w1 = Edge(x2, y2, x0, y0, cx, cy);
                double w2 = Edge(x0, y0, x1, y1, cx, cy);
                if (w0 < 0 || w1 < 0 || w2 < 0)
                {
                    continue; // the centre is outside the triangle
                }
                // The weights say how near the centre is to each corner; they blend the corners' depths.
                double z = (w0 * z0 + w1 * z1 + w2 * z2) / area;
                int r = rows - 1 - py;
                double stored = depth.GetReal(r, px);
                if (z < stored)
                {
                    depth.SetReal(r, px, z);
                    colour.SetText(r, px, name);
                    colour.Mark(r, px, state);
                    painted++;
                }
                else
                {
                    hidden++;
                }
            }
        }
        t.Set("painted", painted);
        t.Set("hidden", hidden);
        return (painted, hidden);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int width = input.GetProperty("width").GetInt32();
        int height = input.GetProperty("height").GetInt32();
        double far = input.GetProperty("far").GetDouble();
        var rows = Enumerable.Range(0, height).Select(k => (height - 1 - k).ToString()).ToList();
        var cols = Enumerable.Range(0, width).Select(x => x.ToString()).ToList();
        TracedPlane scene = t.Plane("scene",
            JsonSerializer.SerializeToElement(new { x_min = 0, x_max = width, y_min = 0, y_max = height }));
        var triangles = input.GetProperty("triangles").EnumerateArray()
            .Select(shape => shape.EnumerateArray()
                .Select(c => new[] { c[0].GetDouble(), c[1].GetDouble(), c[2].GetDouble() }).ToArray())
            .ToList();
        for (int k = 0; k < triangles.Count; k++)
        {
            string name = ((char)('A' + k)).ToString();
            string state = States[k % States.Length];
            double[][] corners = triangles[k];
            t.Legend(state, $"Triangle {name}");
            scene.Path(name, corners.Select(c => (c[0], c[1])), closed: true, state: state);
            int centre = scene.Add((corners[0][0] + corners[1][0] + corners[2][0]) / 3.0,
                (corners[0][1] + corners[1][1] + corners[2][1]) / 3.0, name, "diamond");
            scene.Mark(centre, state);
        }
        // Every pixel starts as far away as anything can be, with no colour.
        var values = Enumerable.Range(0, height).Select(_ => Enumerable.Repeat(far, width).ToArray()).ToArray();
        TracedGrid depth = t.Grid("depth",
            JsonSerializer.SerializeToElement(new { values, row_labels = rows, col_labels = cols }));
        TracedGrid colour = t.Table("colour", rows, cols);
        for (int k = 0; k < triangles.Count; k++)
        {
            string name = ((char)('A' + k)).ToString();
            t.Note($"Draw triangle {name}");
            DrawTriangle(depth, colour, t, name, States[k % States.Length], triangles[k]);
        }
    }
}
