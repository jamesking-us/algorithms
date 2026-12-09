// Quickselect: the value that sorting would put at index k, without sorting everything.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class Quickselect
{
    /// <summary>
    /// Return the k-th smallest value, counting from k = 0 for the minimum.
    /// Rearranges a so that the answer is at index k. Requires 0 &lt;= k &lt; a.Length.
    /// </summary>
    public static int Select(TracedArray a, Tracer t, int k)
    {
        t.Set("k", k);
        a.Pointer("k", k);
        int lo = 0;
        int hi = a.Length - 1;
        while (lo < hi)
        {
            a.Range("search", lo, hi);
            int p = Partition(a, lo, hi);
            if (p == k)
            {
                break;
            }
            if (k < p)
            {
                hi = p - 1;
            }
            else
            {
                lo = p + 1;
            }
        }
        a.Range("search", k, k);
        int answer = a.Get(k);
        a.Mark(k, "path");
        return answer;
    }

    /// <summary>Move everything smaller than the pivot to its left; return the pivot's index.</summary>
    private static int Partition(TracedArray a, int lo, int hi)
    {
        a.Mark(hi, "pivot");
        int i = lo;
        for (int j = lo; j < hi; j++)
        {
            if (a.Less(j, hi))
            {
                a.Swap(i, j);
                i++;
            }
        }
        a.Swap(i, hi);
        a.Mark(i, "done");
        return i;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Select(t.Array("a", input.GetProperty("values")), t, input.GetProperty("k").GetInt32());
}
