// Ternary search: find the peak of values that rise and then fall.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class TernarySearch
{
    /// <summary>
    /// Return the index of the maximum of a unimodal array.
    /// The values must strictly increase up to the maximum and strictly decrease after it
    /// (either side may be empty). Requires a.Length >= 1.
    /// </summary>
    public static int Search(TracedArray a)
    {
        int lo = 0;
        int hi = a.Length - 1;
        a.Range("search", lo, hi);
        while (lo < hi)
        {
            int third = (hi - lo) / 3;
            int m1 = lo + third;
            int m2 = hi - third;
            a.Pointer("m1", m1);
            a.Pointer("m2", m2);
            if (a.Less(m1, m2))
            {
                lo = m1 + 1;  // still rising at m1: the peak is to its right
            }
            else
            {
                hi = m2 - 1;  // already falling at m2: the peak is to its left
            }
            a.Range("search", lo, hi);
        }
        a.Pointer("m1", -1);
        a.Pointer("m2", -1);
        a.Mark(lo, "path");
        return lo;
    }

    public static void Run(JsonElement input, Tracer t) => Search(t.Array("a", input.GetProperty("values")));
}
