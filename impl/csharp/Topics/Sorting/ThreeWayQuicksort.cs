// Quicksort with three-way partitioning (first element as pivot).
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class ThreeWayQuicksort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        Sort(a, t, 0, a.Length - 1);
        a.Range("subarray", 0, -1);
    }

    private static void Sort(TracedArray a, Tracer t, int lo, int hi)
    {
        t.Enter("sort", [("lo", lo), ("hi", hi)]);
        a.Range("subarray", lo, hi);
        if (lo < hi)
        {
            // The pivot is the value that starts at a[lo]. Throughout the loop:
            //   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi] > pivot.
            int lt = lo;
            int i = lo + 1;
            int gt = hi;
            a.Range("pivot block", lt, i - 1);
            while (i <= gt)
            {
                if (a.Less(i, lt)) // smaller: swap it in front of the pivot block
                {
                    a.Swap(lt, i);
                    lt++;
                    i++;
                    a.Range("pivot block", lt, i - 1);
                }
                else if (a.Less(lt, i)) // larger: swap it to the far end
                {
                    a.Swap(i, gt);
                    gt--;
                }
                else // equal: the pivot block grows
                {
                    i++;
                    a.Range("pivot block", lt, i - 1);
                }
            }
            for (int k = lt; k <= gt; k++)
            {
                a.Mark(k, "done");
            }
            a.Range("pivot block", 0, -1);
            Sort(a, t, lo, lt - 1);
            Sort(a, t, gt + 1, hi);
        }
        else if (lo == hi)
        {
            a.Mark(lo, "done");
        }
        t.Exit();
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
