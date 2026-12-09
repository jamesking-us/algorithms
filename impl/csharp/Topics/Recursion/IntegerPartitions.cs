// Integer partitions: count the ways to write n as a sum with the p(n, k) table, then list them, largest parts first.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public static class IntegerPartitions
{
    /// <summary>Fill p(m, k), the number of partitions of m into parts no larger than k, for k &lt;= m &lt;= n.</summary>
    public static int CountPartitions(TracedGrid p, int n)
    {
        p.Set(0, 0, 1); // zero has one partition: the empty sum
        for (int m = 1; m <= n; m++)
        {
            p.Set(m, 0, 0); // a positive number cannot be made from no parts
            for (int k = 1; k <= m; k++)
            {
                // Either no part is as large as k, or one part is k and the rest is a partition of m - k.
                int without = p.Get(m, k - 1);
                int rest = m - k;
                int withK = p.Get(rest, Math.Min(k, rest));
                p.Set(m, k, without + withK);
            }
        }
        p.Mark(n, n, "path");
        return p.Value(n, n);
    }

    /// <summary>Every way to finish the partition in <paramref name="picked"/>: parts summing to rest, none larger than largest.</summary>
    private static void Generate(TracedGrid p, Tracer t, TracedStack parts, List<int> picked, int rest, int largest,
        List<int[]> found)
    {
        t.Enter("partitions", [("rest", rest), ("largest", largest)]);
        p.Get(rest, largest); // how many partitions this call will list
        if (rest == 0)
        {
            found.Add([.. picked]);
            t.Set("partitions listed", found.Count);
            t.Set("latest", string.Join(" + ", picked));
        }
        for (int part = largest; part >= 1; part--)
        {
            // Try the biggest next part first: that gives reverse lexicographic order.
            picked.Add(part);
            parts.Push(part);
            int remaining = rest - part;
            Generate(p, t, parts, picked, remaining, Math.Min(part, remaining), found);
            picked.RemoveAt(picked.Count - 1);
            parts.Pop();
        }
        t.Exit();
    }

    /// <summary>Return every partition of n, each as its parts from largest to smallest, in reverse lexicographic order.</summary>
    public static List<int[]> Partitions(Tracer t, int n)
    {
        var rows = new List<string>();
        var cols = new List<string>();
        for (int m = 0; m <= n; m++)
        {
            rows.Add("m=" + m);
            cols.Add("k=" + m);
        }
        TracedGrid p = t.Table("counts", rows, cols); // counts[m][k] is p(m, k)
        t.Legend("path", "p(n): the number of partitions");
        CountPartitions(p, n);
        TracedStack parts = t.Stack("parts");
        var found = new List<int[]>();
        Generate(p, t, parts, [], n, n, found);
        return found;
    }

    public static void Run(JsonElement input, Tracer t) => Partitions(t, input.GetProperty("n").GetInt32());
}
