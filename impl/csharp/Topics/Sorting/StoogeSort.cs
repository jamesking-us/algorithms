// Stooge sort: sort the first two thirds, then the last two thirds, then the first two thirds again.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class StoogeSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        if (a.Length > 0)
        {
            Sort(a, t, 0, a.Length - 1);
        }
        a.Range("part", 0, -1);
        for (int i = 0; i < a.Length; i++)
        {
            a.Mark(i, "done");
        }
    }

    /// <summary>Sort a[lo..hi].</summary>
    private static void Sort(TracedArray a, Tracer t, int lo, int hi)
    {
        t.Enter("sort", [("lo", lo), ("hi", hi)]);
        a.Range("part", lo, hi);
        if (a.Less(hi, lo))
        {
            a.Swap(lo, hi);
        }
        if (hi - lo + 1 > 2)
        {
            int third = (hi - lo + 1) / 3;
            Sort(a, t, lo, hi - third); // first two thirds
            Sort(a, t, lo + third, hi); // last two thirds: the largest third is now in place
            Sort(a, t, lo, hi - third); // first two thirds again
        }
        t.Exit();
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
