// Prefix sums answer range-sum queries in O(1); difference arrays apply range updates in O(1).
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class PrefixSums
{
    /// <summary>prefix[i] becomes values[0] + ... + values[i-1]; prefix[0] is 0.</summary>
    public static void BuildPrefix(TracedArray values, TracedArray prefix)
    {
        prefix.Set(0, 0);
        for (int i = 0; i < values.Length; i++)
        {
            int value = values.Get(i);
            int before = prefix.Get(i);
            prefix.Set(i + 1, before + value);
        }
    }

    /// <summary>values[lo] + ... + values[hi], from two entries of the prefix array.</summary>
    public static int RangeSum(TracedArray values, TracedArray prefix, Tracer t, int lo, int hi)
    {
        values.Range("query", lo, hi);
        prefix.Pointer("hi + 1", hi + 1);
        prefix.Pointer("lo", lo);
        int uptoHi = prefix.Get(hi + 1);
        int beforeLo = prefix.Get(lo);
        int total = uptoHi - beforeLo;
        t.Set("sum", total);
        return total;
    }

    /// <summary>Add delta to values[lo .. hi] for each update (lo, hi, delta), at O(1) per update.</summary>
    public static void ApplyUpdates(TracedArray values, Tracer t, IReadOnlyList<(int Lo, int Hi, int Delta)> updates)
    {
        int n = values.Length;
        TracedArray diff = t.Array("difference", new int[n + 1]);
        // diff[i] = values[i] - values[i-1]: the values are the prefix sums of diff.
        int previous = 0;
        for (int i = 0; i < n; i++)
        {
            int value = values.Get(i);
            diff.Set(i, value - previous);
            previous = value;
        }
        foreach (var (lo, hi, delta) in updates)
        {
            t.Set("delta", delta);
            values.Range("update", lo, hi);
            int start = diff.Get(lo);
            diff.Set(lo, start + delta); // from lo on, everything rises by delta
            int stop = diff.Get(hi + 1);
            diff.Set(hi + 1, stop - delta); // and from hi + 1 on it falls back
        }
        values.Range("update", 1, 0);
        // One pass of prefix sums turns the differences back into values.
        int running = 0;
        for (int i = 0; i < n; i++)
        {
            int step = diff.Get(i);
            running += step;
            values.Set(i, running);
        }
    }

    /// <summary>prefix[r][c] becomes the sum of the table's top-left r rows by c columns.</summary>
    public static void BuildPrefix2D(TracedGrid table, TracedGrid prefix)
    {
        for (int r = 0; r <= table.Rows; r++)
        {
            prefix.Set(r, 0, 0);
        }
        for (int c = 1; c <= table.Cols; c++)
        {
            prefix.Set(0, c, 0);
        }
        for (int r = 1; r <= table.Rows; r++)
        {
            for (int c = 1; c <= table.Cols; c++)
            {
                int cell = table.Get(r - 1, c - 1);
                int above = prefix.Get(r - 1, c);
                int left = prefix.Get(r, c - 1);
                int corner = prefix.Get(r - 1, c - 1); // counted twice, in above and in left
                prefix.Set(r, c, cell + above + left - corner);
            }
        }
    }

    /// <summary>The sum of table[r1 .. r2][c1 .. c2], from four corners of the prefix table.</summary>
    public static int RectangleSum(TracedGrid table, TracedGrid prefix, Tracer t, int[] query)
    {
        int r1 = query[0], c1 = query[1], r2 = query[2], c2 = query[3];
        for (int r = r1; r <= r2; r++)
        {
            for (int c = c1; c <= c2; c++)
            {
                table.Mark(r, c, "frontier");
            }
        }
        int whole = prefix.Get(r2 + 1, c2 + 1);
        prefix.Mark(r2 + 1, c2 + 1, "path");
        int above = prefix.Get(r1, c2 + 1);
        prefix.Mark(r1, c2 + 1, "rejected");
        int left = prefix.Get(r2 + 1, c1);
        prefix.Mark(r2 + 1, c1, "rejected");
        int corner = prefix.Get(r1, c1);
        prefix.Mark(r1, c1, "path"); // subtracted twice, so added back once
        int total = whole - above - left + corner;
        t.Set("sum", total);
        return total;
    }

    private static void ClearRectangle(TracedGrid table, TracedGrid prefix, int[] query)
    {
        int r1 = query[0], c1 = query[1], r2 = query[2], c2 = query[3];
        for (int r = r1; r <= r2; r++)
        {
            for (int c = c1; c <= c2; c++)
            {
                table.Mark(r, c, "idle");
            }
        }
        prefix.Mark(r2 + 1, c2 + 1, "idle");
        prefix.Mark(r1, c2 + 1, "idle");
        prefix.Mark(r2 + 1, c1, "idle");
        prefix.Mark(r1, c1, "idle");
    }

    private static List<string> Numbered(int count) => Enumerable.Range(0, count).Select(i => i.ToString()).ToList();

    private static int[] Ints(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToArray();

    public static void Run(JsonElement input, Tracer t)
    {
        if (input.TryGetProperty("values", out JsonElement valuesInput))
        {
            TracedArray values = t.Array("values", valuesInput);
            int[][] queries = input.GetProperty("queries").EnumerateArray().Select(Ints).ToArray();
            if (queries.Length > 0)
            {
                TracedArray prefix = t.Array("prefix", new int[values.Length + 1]);
                BuildPrefix(values, prefix);
                foreach (int[] query in queries)
                {
                    RangeSum(values, prefix, t, query[0], query[1]);
                }
                values.Range("query", 1, 0);
            }
            var updates = input.GetProperty("updates").EnumerateArray().Select(Ints).Select(u => (u[0], u[1], u[2])).ToList();
            if (updates.Count > 0)
            {
                ApplyUpdates(values, t, updates);
            }
        }
        if (input.TryGetProperty("table", out JsonElement tableInput))
        {
            TracedGrid table = t.Grid("table", tableInput);
            TracedGrid prefixTable = t.Table("prefix", Numbered(table.Rows + 1), Numbered(table.Cols + 1));
            BuildPrefix2D(table, prefixTable);
            int[][] rectangles = input.GetProperty("rectangles").EnumerateArray().Select(Ints).ToArray();
            for (int i = 0; i < rectangles.Length; i++)
            {
                if (i > 0)
                {
                    ClearRectangle(table, prefixTable, rectangles[i - 1]);
                }
                RectangleSum(table, prefixTable, t, rectangles[i]);
            }
        }
    }
}
