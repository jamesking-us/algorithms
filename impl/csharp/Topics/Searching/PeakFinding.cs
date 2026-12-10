// Peak finding: binary search on the slope finds a value no smaller than its neighbours, in a row of values
// or, column by column, in a grid.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class PeakFinding
{
    /// <summary>
    /// Return an index i with a[i] &gt;= a[i - 1] and a[i] &gt;= a[i + 1] (a missing neighbour counts as smaller).
    /// </summary>
    public static int FindPeak(TracedArray a, Tracer t)
    {
        int lo = 0;
        int hi = a.Length - 1;
        a.Range("search", lo, hi);
        while (lo < hi)
        {
            int mid = lo + (hi - lo) / 2;
            a.Pointer("mid", mid);
            if (a.Less(mid, mid + 1))
            {
                // Uphill to the right: walking right from mid must reach a peak before the end.
                t.Note($"a[{mid}] < a[{mid + 1}]: the slope rises, so a peak lies to the right");
                for (int i = lo; i <= mid; i++)
                {
                    a.Mark(i, "rejected");
                }
                lo = mid + 1;
            }
            else
            {
                // Level or downhill: walking left from mid + 1 must reach a peak at or after lo.
                t.Note($"a[{mid}] >= a[{mid + 1}]: the slope falls, so a peak lies at {mid} or to its left");
                for (int i = mid + 1; i <= hi; i++)
                {
                    a.Mark(i, "rejected");
                }
                hi = mid;
            }
            a.Range("search", lo, hi);
        }
        a.Pointer("mid", -1);
        a.Mark(lo, "path");
        return lo;
    }

    /// <summary>Return (r, c) whose value is no smaller than the four cells around it.</summary>
    public static (int Row, int Col) FindPeak2D(TracedGrid m, Tracer t)
    {
        int lo = 0;
        int hi = m.Cols - 1;
        while (true)
        {
            int mid = lo + (hi - lo) / 2;
            t.Set("column", mid);
            // The largest value in the middle column is no smaller than anything above or below it.
            int best = 0;
            int top = m.Get(0, mid);
            for (int r = 1; r < m.Rows; r++)
            {
                int value = m.Get(r, mid);
                if (value > top)
                {
                    best = r;
                    top = value;
                }
            }
            m.Mark(best, mid, "active");
            int left = mid > 0 ? m.Get(best, mid - 1) : top;
            if (left > top)
            {
                t.Note($"{left} on the left beats the column's largest, {top}: a peak lies in the columns to the left");
                for (int c = mid; c <= hi; c++)
                {
                    for (int r = 0; r < m.Rows; r++)
                    {
                        m.Mark(r, c, "rejected");
                    }
                }
                hi = mid - 1;
                continue;
            }
            int right = mid < m.Cols - 1 ? m.Get(best, mid + 1) : top;
            if (right > top)
            {
                t.Note($"{right} on the right beats the column's largest, {top}: a peak lies in the columns to the right");
                for (int c = lo; c <= mid; c++)
                {
                    for (int r = 0; r < m.Rows; r++)
                    {
                        m.Mark(r, c, "rejected");
                    }
                }
                lo = mid + 1;
                continue;
            }
            t.Note($"{top} is the largest in its column and no smaller than its left and right neighbours: a peak");
            m.Mark(best, mid, "path");
            return (best, mid);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        if (input.TryGetProperty("values", out JsonElement values))
        {
            FindPeak(t.Array("a", values), t);
        }
        else
        {
            FindPeak2D(t.Grid("heights", input.GetProperty("heights")), t);
        }
    }
}
