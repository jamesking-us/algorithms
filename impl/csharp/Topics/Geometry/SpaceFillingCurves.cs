// Space-filling curves on a 2^k by 2^k grid. The Z-order (Morton) curve numbers a cell by interleaving the bits
// of x and y; the Hilbert curve does the same with a rotation of the quadrant at every level, so that consecutive
// cells always touch. A rectangle of cells becomes a set of index ranges along the curve: fewer ranges, fewer
// separate reads from a sorted index.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class SpaceFillingCurves
{
    // Columns of the encoding table.
    private const int XBit = 0, YBit = 1, ZDigit = 2, HX = 3, HY = 4, HDigit = 5;

    /// <summary>Interleave the bits: x's bits go to the even positions, y's to the odd ones.</summary>
    public static int ZIndex(int x, int y, int order)
    {
        int z = 0;
        for (int b = 0; b < order; b++)
        {
            z |= ((x >> b) & 1) << (2 * b);
            z |= ((y >> b) & 1) << (2 * b + 1);
        }
        return z;
    }

    /// <summary>The cell with Z index z: de-interleave the bits.</summary>
    public static (int X, int Y) ZCell(int z, int order)
    {
        int x = 0;
        int y = 0;
        for (int b = 0; b < order; b++)
        {
            x |= ((z >> (2 * b)) & 1) << b;
            y |= ((z >> (2 * b + 1)) & 1) << b;
        }
        return (x, y);
    }

    /// <summary>Turn a quadrant of side s so that the curve inside it starts and ends where the order above needs it.</summary>
    public static (int X, int Y) Rotate(int s, int x, int y, int rx, int ry)
    {
        if (ry == 0)
        {
            if (rx == 1)
            {
                x = s - 1 - x;
                y = s - 1 - y;
            }
            (x, y) = (y, x);
        }
        return (x, y);
    }

    /// <summary>
    /// Pick the quadrant from the top bits, add the cells of the quadrants before it, rotate, and repeat.
    /// With a table, each level's bits and digit are shown in its row.
    /// </summary>
    public static int HilbertIndex(int x, int y, int order, TracedGrid? table)
    {
        int n = 1 << order;
        int d = 0;
        int s = n / 2;
        int level = 0;
        while (s > 0)
        {
            int rx = (x & s) != 0 ? 1 : 0;
            int ry = (y & s) != 0 ? 1 : 0;
            int digit = (3 * rx) ^ ry; // which quarter of the curve, 0 to 3, the cell is in at this level
            if (table != null)
            {
                table.Set(level, HX, rx);
                table.Set(level, HY, ry);
                table.Set(level, HDigit, digit);
            }
            d += s * s * digit;
            (x, y) = Rotate(n, x, y, rx, ry);
            s /= 2;
            level++;
        }
        return d;
    }

    /// <summary>The cell with Hilbert index d, built up from the lowest level.</summary>
    public static (int X, int Y) HilbertCell(int d, int order)
    {
        int n = 1 << order;
        int x = 0;
        int y = 0;
        int t = d;
        for (int s = 1; s < n; s *= 2)
        {
            int rx = 1 & (t / 2);
            int ry = 1 & (t ^ rx);
            (x, y) = Rotate(s, x, y, rx, ry);
            x += s * rx;
            y += s * ry;
            t /= 4;
        }
        return (x, y);
    }

    private static (int X, int Y) Cell(int d, int order, bool hilbert) => hilbert ? HilbertCell(d, order) : ZCell(d, order);

    /// <summary>Draw the curve four cells at a time. Returns how many of its steps jump to a cell that does not touch.</summary>
    public static int Draw(TracedPlane plane, int order, bool hilbert)
    {
        int n = 1 << order;
        var cells = new List<(double X, double Y)>();
        int jumps = 0;
        (int X, int Y) previous = (0, 0);
        for (int d = 0; d < n * n; d++)
        {
            (int X, int Y) cell = Cell(d, order, hilbert);
            if (d > 0 && Math.Abs(cell.X - previous.X) + Math.Abs(cell.Y - previous.Y) > 1)
            {
                jumps++;
            }
            cells.Add((cell.X, cell.Y));
            previous = cell;
            if (d % 4 == 3 || d == n * n - 1)
            {
                plane.Path("curve", cells, false, "visited");
            }
        }
        return jumps;
    }

    /// <summary>Sorted indexes grouped into runs of consecutive numbers.</summary>
    public static List<(int Lo, int Hi)> Ranges(List<int> indexes)
    {
        var runs = new List<(int Lo, int Hi)>();
        foreach (int d in indexes)
        {
            if (runs.Count > 0 && runs[^1].Hi == d - 1)
            {
                runs[^1] = (runs[^1].Lo, d);
            }
            else
            {
                runs.Add((d, d));
            }
        }
        return runs;
    }

    /// <summary>Turn the rectangle of cells into ranges along the curve, and draw each range. Returns the number of ranges.</summary>
    public static int Query(TracedPlane plane, int[] box, int order, bool hilbert, Tracer t)
    {
        int x1 = box[0], y1 = box[1], x2 = box[2], y2 = box[3];
        plane.Path("query", [(x1 - 0.5, y1 - 0.5), (x2 + 0.5, y1 - 0.5), (x2 + 0.5, y2 + 0.5), (x1 - 0.5, y2 + 0.5)],
            true, "frontier");
        var indexes = new List<int>();
        for (int y = y1; y <= y2; y++)
        {
            for (int x = x1; x <= x2; x++)
            {
                indexes.Add(hilbert ? HilbertIndex(x, y, order, null) : ZIndex(x, y, order));
            }
        }
        indexes.Sort();
        TracedSymbolList found = t.SymbolList(hilbert ? "Hilbert ranges" : "Z ranges");
        List<(int Lo, int Hi)> runs = Ranges(indexes);
        for (int k = 0; k < runs.Count; k++)
        {
            (int lo, int hi) = runs[k];
            var cells = new List<(double X, double Y)>();
            for (int d = lo; d <= hi; d++)
            {
                (int X, int Y) cell = Cell(d, order, hilbert);
                cells.Add((cell.X, cell.Y));
            }
            if (cells.Count == 1)
            {
                (double x, double y) = cells[0];
                cells = [(x - 0.25, y), (x + 0.25, y)]; // a range of one cell is drawn as a short stroke
            }
            plane.Path($"range {k + 1}", cells, false, "target");
            found.Append(hi > lo ? $"{lo}-{hi}" : lo.ToString());
        }
        return runs.Count;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Curve");
        t.Legend("frontier", "Query");
        t.Legend("target", "Range read");
        int order = input.GetProperty("order").GetInt32();
        int n = 1 << order;
        int px = input.GetProperty("point")[0].GetInt32();
        int py = input.GetProperty("point")[1].GetInt32();
        JsonElement spec = JsonSerializer.SerializeToElement(new
        {
            x_min = -0.5, x_max = n - 0.5, y_min = -0.5, y_max = n - 0.5, x_label = "x", y_label = "y",
        });
        TracedPlane zPlane = t.Plane("Z-order", spec);
        TracedPlane hPlane = t.Plane("Hilbert", spec);
        t.Note($"The grid is {n} by {n}. The Z-order curve visits the cells in the order of their interleaved bits");
        int zJumps = Draw(zPlane, order, false);
        t.Set("Z jumps", zJumps);
        t.Note("The Hilbert curve visits the same cells, turning each quadrant so that every step is to a neighbour");
        int hJumps = Draw(hPlane, order, true);
        t.Set("Hilbert jumps", hJumps);
        zPlane.Add(px, py, "P", "diamond");
        hPlane.Add(px, py, "P", "diamond");
        TracedGrid table = t.Table("encoding", Enumerable.Range(0, order).Select(level => $"bit {order - 1 - level}").ToList(),
            ["x", "y", "Z digit", "Hilbert x", "Hilbert y", "Hilbert digit"]);
        for (int level = 0; level < order; level++)
        {
            int b = order - 1 - level;
            int xb = (px >> b) & 1;
            int yb = (py >> b) & 1;
            table.Set(level, XBit, xb);
            table.Set(level, YBit, yb);
            table.Set(level, ZDigit, 2 * yb + xb);
        }
        int z = ZIndex(px, py, order);
        t.Set("Z index", z);
        t.Note($"P = ({px}, {py}). Its Z index is its digits read top to bottom, two bits each: {z}. The Hilbert digits " +
               "come from the same bits after each level's rotation");
        int h = HilbertIndex(px, py, order, table);
        t.Set("Hilbert index", h);
        int[] box = input.GetProperty("query").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        int zRanges = Query(zPlane, box, order, false, t);
        t.Set("Z ranges", zRanges);
        int hRanges = Query(hPlane, box, order, true, t);
        t.Set("Hilbert ranges", hRanges);
        string unit = zRanges == 1 ? "range" : "ranges";
        t.Note($"The query covers {(box[2] - box[0] + 1) * (box[3] - box[1] + 1)} cells. Read from an index sorted along the curve, it " +
               $"takes {zRanges} {unit} on the Z curve and {hRanges} on the Hilbert curve");
    }
}
