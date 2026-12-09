// Kadane's algorithm: the contiguous run of values with the largest sum, in one pass.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class Kadane
{
    /// <summary>Return (lo, hi, total): a[lo..hi] has the largest sum of any non-empty run in a.</summary>
    public static (int Lo, int Hi, int Total) MaxSubarray(TracedArray a, Tracer t)
    {
        a.Pointer("i", 0);
        int current = a.Get(0); // the largest sum of a run that ends exactly at i
        int start = 0; // where that run begins
        a.Pointer("start", start);
        t.Set("current sum", current);
        int best = current;
        int lo = 0;
        int hi = 0;
        a.Range("best window", lo, hi);
        t.Set("best sum", best);

        for (int i = 1; i < a.Length; i++)
        {
            a.Pointer("i", i);
            int x = a.Get(i);
            if (current < 0)
            {
                current = x; // a run that sums to less than nothing is not worth extending
                start = i;
                a.Pointer("start", start);
            }
            else
            {
                current += x;
            }
            t.Set("current sum", current);
            if (current > best)
            {
                best = current;
                lo = start;
                hi = i;
                a.Range("best window", lo, hi);
                t.Set("best sum", best);
            }
        }
        return (lo, hi, best);
    }

    public static void Run(JsonElement input, Tracer t) => MaxSubarray(t.Array("a", input.GetProperty("values")), t);
}
