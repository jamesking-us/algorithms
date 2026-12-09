// Pascal's triangle: each row of binomial coefficients is built from the row above, every entry the sum of the two above it.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class PascalsTriangle
{
    private static List<string> Labels(int count) => Enumerable.Range(0, count).Select(k => k.ToString()).ToList();

    /// <summary>
    /// Fill a table with rows 0 to rows - 1 of the triangle: row n, column k holds C(n, k), the ways to choose k of n.
    /// rows must be at most 32, so that every entry is below 2^31.
    /// </summary>
    public static TracedGrid Build(int rows, Tracer t)
    {
        TracedGrid triangle = t.Table("triangle", Labels(rows), Labels(rows));
        for (int n = 0; n < rows; n++)
        {
            triangle.Set(n, 0, 1); // one way to choose nothing
            for (int k = 1; k < n; k++)
            {
                // Choose k of n: either the last item is left out (k of the n - 1 others) or it is taken (k - 1 of them).
                int left = triangle.Get(n - 1, k - 1);
                int right = triangle.Get(n - 1, k);
                triangle.Set(n, k, left + right);
            }
            if (n > 0)
            {
                triangle.Set(n, n, 1); // one way to choose everything
            }
        }
        return triangle;
    }

    /// <summary>Add up each row into a table beside the triangle: row n sums to 2^n.</summary>
    public static List<int> RowSums(TracedGrid triangle, Tracer t)
    {
        int rows = triangle.Rows;
        TracedGrid sums = t.Table("row sums", Labels(rows), ["sum"]);
        var totals = new List<int>();
        for (int n = 0; n < rows; n++)
        {
            int total = 0;
            for (int k = 0; k <= n; k++)
            {
                total += triangle.Get(n, k);
            }
            sums.Set(n, 0, total);
            totals.Add(total);
        }
        t.Note($"Every row sums to a power of two: row {rows - 1} gives {totals[^1]}, the number of subsets of {rows - 1} things");
        return totals;
    }

    /// <summary>Add column `column` from its first entry down to row `last`; the total is the entry below and to the right.</summary>
    public static int HockeyStick(TracedGrid triangle, int column, int last, Tracer t)
    {
        int total = 0;
        for (int n = column; n <= last; n++)
        {
            triangle.Mark(n, column, "path");
            total += triangle.Get(n, column);
            t.Set("total", total);
        }
        triangle.Mark(last + 1, column + 1, "target");
        int below = triangle.Get(last + 1, column + 1);
        t.Note($"C({column}, {column}) + … + C({last}, {column}) = {total} = C({last + 1}, {column + 1}): the hockey stick");
        return below;
    }

    /// <summary>Add the entries on each shallow diagonal, n + k = d, going up and to the right: the totals are Fibonacci numbers.</summary>
    public static List<int> ShallowDiagonals(TracedGrid triangle, Tracer t)
    {
        int rows = triangle.Rows;
        TracedGrid sums = t.Table("diagonal sums", Labels(rows), ["sum"]);
        var totals = new List<int>();
        for (int d = 0; d < rows; d++)
        {
            int total = 0;
            for (int k = 0; k <= d / 2; k++) // row d - k, column k: below the end of the row while k <= d - k
            {
                triangle.Mark(d - k, k, "active");
                total += triangle.Get(d - k, k);
            }
            sums.Set(d, 0, total);
            totals.Add(total);
            for (int k = 0; k <= d / 2; k++)
            {
                triangle.Mark(d - k, k, "idle");
            }
        }
        t.Note($"Each diagonal sum is the sum of the two before it: {string.Join(", ", totals)}");
        return totals;
    }

    /// <summary>Mark the odd entries. Taken modulo 2, the triangle draws Sierpiński's triangle.</summary>
    public static int OddEntries(TracedGrid triangle, Tracer t)
    {
        int count = 0;
        for (int n = 0; n < triangle.Rows; n++)
        {
            for (int k = 0; k <= n; k++)
            {
                if (triangle.Value(n, k) % 2 == 1) // every entry was just written: look without reading it again
                {
                    triangle.Mark(n, k, "done");
                    count++;
                }
            }
        }
        t.Note($"{count} of the entries are odd: modulo 2, each row is the one above added to itself shifted by one");
        return count;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid triangle = Build(input.GetProperty("rows").GetInt32(), t);
        switch (input.GetProperty("show").GetString())
        {
            case "row-sums":
                RowSums(triangle, t);
                break;
            case "hockey-stick":
                HockeyStick(triangle, input.GetProperty("column").GetInt32(), input.GetProperty("last").GetInt32(), t);
                break;
            case "diagonals":
                ShallowDiagonals(triangle, t);
                break;
            default:
                OddEntries(triangle, t);
                break;
        }
    }
}
