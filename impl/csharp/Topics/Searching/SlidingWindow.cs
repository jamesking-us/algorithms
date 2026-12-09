// Sliding window: the largest sum of k consecutive values, in one pass.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class SlidingWindow
{
    /// <summary>Return the largest sum of any k consecutive values. Requires 1 &lt;= k &lt;= a.Length.</summary>
    public static int MaxWindowSum(TracedArray a, Tracer t, int k)
    {
        t.Set("k", k);
        a.Range("window", 0, k - 1);
        int total = 0;
        for (int i = 0; i < k; i++)
        {
            total += a.Get(i);
        }
        t.Set("sum", total);
        int best = total;
        int bestStart = 0;
        t.Set("best", best);
        a.Pointer("best", bestStart);

        for (int right = k; right < a.Length; right++)
        {
            int left = right - k + 1;
            total += a.Get(right);  // this value enters the window
            total -= a.Get(left - 1);  // this value leaves it
            a.Range("window", left, right);
            t.Set("sum", total);
            if (total > best)
            {
                best = total;
                bestStart = left;
                t.Set("best", best);
                a.Pointer("best", bestStart);
            }
        }

        a.Range("window", bestStart, bestStart + k - 1);
        for (int i = bestStart; i < bestStart + k; i++)
        {
            a.Mark(i, "path");
        }
        return best;
    }

    public static void Run(JsonElement input, Tracer t) =>
        MaxWindowSum(t.Array("a", input.GetProperty("values")), t, input.GetProperty("k").GetInt32());
}
