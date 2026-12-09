// Quicksort with Lomuto partitioning (last element as pivot).
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class Quicksort
{
    public static void Sort(TracedArray a, Tracer t) => Sort(a, t, 0, a.Length - 1);

    private static void Sort(TracedArray a, Tracer t, int lo, int hi)
    {
        t.Enter("sort", [("lo", lo), ("hi", hi)]);
        a.Range("subarray", lo, hi);
        if (lo < hi)
        {
            int p = Partition(a, lo, hi);
            Sort(a, t, lo, p - 1);
            Sort(a, t, p + 1, hi);
        }
        else if (lo == hi)
        {
            a.Mark(lo, "done");
        }
        t.Exit();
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

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
