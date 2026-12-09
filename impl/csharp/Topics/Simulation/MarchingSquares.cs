// Marching squares: draw the contour line where a sampled field crosses a level, one square cell at a time.
//
// The field is known only at the corners of a grid of cells. A corner is inside if its value is at or above the
// level. Each cell turns its four corners into a 4-bit case number (top left 8, top right 4, bottom right 2,
// bottom left 1), and a table of the 16 cases says which of the cell's edges the contour crosses and how to join
// them. Where it crosses an edge is found by linear interpolation between the two corner values. Cases 5 and 10,
// two inside corners facing each other diagonally, are ambiguous: the average of the four corners decides whether
// the inside corners join through the middle of the cell.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class MarchingSquares
{
    private enum Edge { Top, Right, Bottom, Left }

    // The pairs of edges each case joins with a line. Cases 5 and 10 are given for a middle that is outside;
    // `Segments` swaps them when the middle is inside.
    private static readonly (Edge, Edge)[][] Cases =
    [
        [], [(Edge.Left, Edge.Bottom)], [(Edge.Bottom, Edge.Right)], [(Edge.Left, Edge.Right)],
        [(Edge.Top, Edge.Right)], [(Edge.Left, Edge.Bottom), (Edge.Top, Edge.Right)], [(Edge.Top, Edge.Bottom)],
        [(Edge.Left, Edge.Top)],
        [(Edge.Left, Edge.Top)], [(Edge.Top, Edge.Bottom)], [(Edge.Left, Edge.Top), (Edge.Bottom, Edge.Right)],
        [(Edge.Top, Edge.Right)],
        [(Edge.Left, Edge.Right)], [(Edge.Bottom, Edge.Right)], [(Edge.Left, Edge.Bottom)], [],
    ];

    /// <summary>The cell's four corner bits: top left 8, top right 4, bottom right 2, bottom left 1.</summary>
    private static int CaseNumber(int[][] values, int r, int c, double level)
    {
        int number = 0;
        if (values[r][c] >= level) number += 8;
        if (values[r][c + 1] >= level) number += 4;
        if (values[r + 1][c + 1] >= level) number += 2;
        if (values[r + 1][c] >= level) number += 1;
        return number;
    }

    /// <summary>
    /// The edge pairs to join. In the two saddle cases a middle at or above the level joins the inside corners,
    /// which cuts off the two outside corners instead.
    /// </summary>
    private static (Edge, Edge)[] Segments(int[][] values, int r, int c, int number, double level)
    {
        if (number == 5 || number == 10)
        {
            int middle = values[r][c] + values[r][c + 1] + values[r + 1][c + 1] + values[r + 1][c];
            if (middle >= 4.0 * level) return Cases[15 - number];
        }
        return Cases[number];
    }

    /// <summary>
    /// Where the contour crosses an edge of cell (r, c), interpolated between the edge's two corners. Corner (i, j)
    /// of the grid is at x = j, y = rows - i, so the picture is the right way up.
    /// </summary>
    private static (double X, double Y) Crossing(int[][] values, int rows, int r, int c, Edge edge, double level)
    {
        var (r1, c1, r2, c2) = edge switch
        {
            Edge.Top => (r, c, r, c + 1),
            Edge.Right => (r, c + 1, r + 1, c + 1),
            Edge.Bottom => (r + 1, c, r + 1, c + 1),
            _ => (r, c, r + 1, c),
        };
        int a = values[r1][c1];
        int b = values[r2][c2];
        double t = (level - a) / (b - a);
        return (c1 + t * (c2 - c1), (rows - r1) + t * ((rows - r2) - (rows - r1)));
    }

    /// <summary>Visit every cell, record its case and draw its pieces of contour. Returns the number of pieces.</summary>
    public static int Contour(TracedPlane plane, TracedGrid cases, Tracer t, int[][] values, double level)
    {
        int rows = values.Length - 1, cols = values[0].Length - 1;
        int pieces = 0;
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                plane.Path("cell", [(c, rows - r), (c + 1, rows - r), (c + 1, rows - r - 1), (c, rows - r - 1)],
                           closed: true, state: "active");
                int number = CaseNumber(values, r, c, level);
                cases.Set(r, c, number);
                foreach (var (edge1, edge2) in Segments(values, r, c, number, level))
                {
                    pieces++;
                    plane.Path($"piece {pieces}", [Crossing(values, rows, r, c, edge1, level),
                                                   Crossing(values, rows, r, c, edge2, level)], state: "path");
                }
            }
        }
        plane.Path("cell", []);
        t.Set("pieces", pieces);
        return pieces;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Inside (at or above the level)");
        t.Legend("active", "Cell being cased");
        t.Legend("path", "Contour");
        int[][] values = input.GetProperty("values").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(v => v.GetInt32()).ToArray()).ToArray();
        double level = input.GetProperty("level").GetDouble();
        int rows = values.Length - 1, cols = values[0].Length - 1;
        TracedPlane plane = t.Plane("field", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = cols, y_min = 0, y_max = rows }));
        plane.SetField(cols + 1, rows + 1, (x, y) => values[rows - (int)y][(int)x]);
        var inside = new List<int>();
        for (int i = 0; i <= rows; i++)
        {
            for (int j = 0; j <= cols; j++)
            {
                int point = plane.Add(j, rows - i, values[i][j].ToString());
                if (values[i][j] >= level) inside.Add(point);
            }
        }
        plane.MarkAll(inside, "done");
        TracedGrid cases = t.Grid("cases", JsonSerializer.SerializeToElement(
            new { cells = Enumerable.Repeat(new string('.', cols), rows).ToArray() }));
        t.Set("level", level);
        Contour(plane, cases, t, values, level);
    }
}
