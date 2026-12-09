// Scanline polygon fill: paint a polygon row by row, between the edges that cross each row.
//
// An edge table files every edge under the lowest row it reaches. Sweeping up the rows, edges
// join the active edge list when their row comes and leave it after their top. Sorted by where
// they cross the row, the active edges pair up: the pixels between the first and second are
// inside, between the third and fourth, and so on. Each edge's crossing moves by a fixed step
// from one row to the next, kept as an exact fraction in integers.
using System.Text.Json;
using Algoviz;

namespace Topics.Geometry;

public static class ScanlineFill
{
    private const string Labels = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    /// <summary>An edge crosses row y at x = Num / Dy, and Num grows by Dx from one row to the next.</summary>
    private sealed class Edge(int yMax, int num, int dy, int dx)
    {
        public int YMax { get; } = yMax;
        public int Num { get; set; } = num;
        public int Dy { get; } = dy;
        public int Dx { get; } = dx;
    }

    /// <summary>Edge i of an n-cornered polygon runs from corner i to the next corner, so AB, BC, ..., and back to A.</summary>
    private static string EdgeName(int i, int n) => $"{Labels[i]}{Labels[(i + 1) % n]}";

    /// <summary>The smallest integer at least a / b, for a &gt;= 0 and b &gt; 0.</summary>
    private static int CeilDiv(int a, int b) => (a + b - 1) / b;

    /// <summary>File every edge that is not horizontal under its lowest row.</summary>
    private static List<Edge> BuildEdgeTable(TracedBuckets table, int[][] polygon, int yLow)
    {
        var edges = new List<Edge>();
        int n = polygon.Length;
        for (int i = 0; i < n; i++)
        {
            int xa = polygon[i][0], ya = polygon[i][1], xb = polygon[(i + 1) % n][0], yb = polygon[(i + 1) % n][1];
            if (ya > yb)
            {
                (xa, ya, xb, yb) = (xb, yb, xa, ya);
            }
            edges.Add(new Edge(yb, xa * (yb - ya), yb - ya, xb - xa));
            if (ya != yb)
            {
                table.Put(ya - yLow, i, label: EdgeName(i, n));
            }
        }
        return edges;
    }

    /// <summary>Does edge a cross the row left of edge b? Ties go to the edge that leans further left, then the first.</summary>
    private static bool ComesBefore(List<Edge> edges, int a, int b)
    {
        Edge ea = edges[a], eb = edges[b];
        long xa = (long)ea.Num * eb.Dy, xb = (long)eb.Num * ea.Dy;
        if (xa != xb)
        {
            return xa < xb;
        }
        long sa = (long)ea.Dx * eb.Dy, sb = (long)eb.Dx * ea.Dy;
        if (sa != sb)
        {
            return sa < sb;
        }
        return a < b;
    }

    /// <summary>
    /// Fill the polygon with the even-odd rule. A pixel is filled when its centre is inside, or on a
    /// left or bottom edge. Returns the number of pixels filled.
    /// </summary>
    public static int Fill(TracedGrid pixels, TracedBuckets table, TracedGrid activeEdges, Tracer t, int[][] polygon)
    {
        int n = polygon.Length;
        int yLow = polygon.Min(c => c[1]);
        int yHigh = polygon.Max(c => c[1]);
        List<Edge> edges = BuildEdgeTable(table, polygon, yLow);
        var rows = new int[n]; // each edge's row in the active edges table
        int count = 0;
        for (int i = 0; i < n; i++)
        {
            rows[i] = edges[i].Dy != 0 ? count++ : -1;
        }
        var active = new List<int>();
        int filled = 0;
        for (int y = yLow; y < yHigh; y++)
        {
            t.Set("y", y);
            // Edges whose lowest row this is join the active list.
            int bucket = y - yLow;
            while (table.Size(bucket) > 0)
            {
                int i = table.PeekKey(bucket, 0);
                table.Remove(bucket, 0);
                active.Add(i);
                Edge e = edges[i];
                activeEdges.SetReal(rows[i], 0, (double)e.Num / e.Dy);
                activeEdges.SetReal(rows[i], 1, (double)e.Dx / e.Dy);
                activeEdges.Set(rows[i], 2, e.YMax);
            }
            // Keep the list sorted by where each edge crosses this row (insertion sort: it is nearly sorted).
            for (int k = 1; k < active.Count; k++)
            {
                for (int j = k; j > 0 && ComesBefore(edges, active[j], active[j - 1]); j--)
                {
                    (active[j], active[j - 1]) = (active[j - 1], active[j]);
                }
            }
            t.Set("active edges", string.Join(" ", active.Select(i => EdgeName(i, n))));
            // Fill between the first and second crossing, the third and fourth, and so on.
            int r = pixels.Rows - 1 - y;
            for (int k = 0; k + 1 < active.Count; k += 2)
            {
                Edge left = edges[active[k]], right = edges[active[k + 1]];
                activeEdges.Mark(rows[active[k]], 0, "active");
                activeEdges.Mark(rows[active[k + 1]], 0, "active");
                for (int x = CeilDiv(left.Num, left.Dy); x < CeilDiv(right.Num, right.Dy); x++)
                {
                    pixels.Mark(r, x, "done");
                    filled++;
                }
                activeEdges.Mark(rows[active[k]], 0, "idle");
                activeEdges.Mark(rows[active[k + 1]], 0, "idle");
            }
            // Edges whose top is the next row leave; the others step their crossing along.
            var still = new List<int>();
            foreach (int i in active)
            {
                Edge e = edges[i];
                if (e.YMax == y + 1)
                {
                    activeEdges.Clear(rows[i], 0);
                    activeEdges.Clear(rows[i], 1);
                    activeEdges.Clear(rows[i], 2);
                    activeEdges.Mark(rows[i], 0, "rejected");
                }
                else
                {
                    e.Num += e.Dx;
                    activeEdges.SetReal(rows[i], 0, (double)e.Num / e.Dy);
                    still.Add(i);
                }
            }
            active = still;
        }
        t.Set("filled", filled);
        return filled;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Corner");
        t.Legend("done", "Filled");
        t.Legend("active", "Span ends");
        t.Legend("rejected", "Finished");
        int width = input.GetProperty("width").GetInt32();
        int height = input.GetProperty("height").GetInt32();
        int[][] polygon = input.GetProperty("polygon").EnumerateArray()
            .Select(c => new[] { c[0].GetInt32(), c[1].GetInt32() }).ToArray();
        int n = polygon.Length;
        var rowLabels = Enumerable.Range(0, height).Select(k => (height - 1 - k).ToString()).ToList();
        var colLabels = Enumerable.Range(0, width).Select(x => x.ToString()).ToList();
        TracedGrid pixels = t.Table("pixels", rowLabels, colLabels);
        foreach (int[] corner in polygon)
        {
            pixels.Mark(height - 1 - corner[1], corner[0], "target");
        }
        int yLow = polygon.Min(c => c[1]);
        int yHigh = polygon.Max(c => c[1]);
        var scanlines = Enumerable.Range(yLow, yHigh - yLow).Select(y => FormattableString.Invariant($"y={y}")).ToList();
        TracedBuckets table = t.Buckets("edge table", yHigh - yLow, scanlines);
        var names = Enumerable.Range(0, n).Where(i => polygon[i][1] != polygon[(i + 1) % n][1]).Select(i => EdgeName(i, n)).ToList();
        TracedGrid activeEdges = t.Table("active edges", names, ["x", "dx/dy", "y max"]);
        Fill(pixels, table, activeEdges, t, polygon);
    }
}
