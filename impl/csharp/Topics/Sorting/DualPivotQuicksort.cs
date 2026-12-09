// Dual-pivot quicksort (Yaroslavskiy): two pivots split each range into three parts.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class DualPivotQuicksort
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
            // The pivots are p = a[lo] and q = a[hi], with p <= q. Throughout the loop:
            //   a[lo+1..lt-1] < p,  p <= a[lt..k-1] <= q,  a[k..gt] not examined yet,  a[gt+1..hi-1] > q.
            if (a.Less(hi, lo))
            {
                a.Swap(lo, hi);
            }
            a.Mark(lo, "pivot");
            a.Mark(hi, "pivot");
            int lt = lo + 1;
            int k = lo + 1;
            int gt = hi - 1;
            a.Pointer("lt", lt);
            a.Pointer("gt", gt);
            while (k <= gt)
            {
                a.Pointer("k", k);
                if (a.Less(k, lo)) // smaller than p: swap it to the left part
                {
                    a.Swap(k, lt);
                    lt++;
                    a.Pointer("lt", lt);
                }
                else if (a.Less(hi, k)) // larger than q: find a value from the right end that is not
                {
                    while (k < gt && a.Less(hi, gt))
                    {
                        gt--;
                        a.Pointer("gt", gt);
                    }
                    a.Swap(k, gt);
                    gt--;
                    a.Pointer("gt", gt);
                    if (a.Less(k, lo)) // the value that came back may belong on the left
                    {
                        a.Swap(k, lt);
                        lt++;
                        a.Pointer("lt", lt);
                    }
                }
                k++;
            }
            a.Pointer("k", -1);
            a.Pointer("lt", -1);
            a.Pointer("gt", -1);
            lt--;
            gt++;
            a.Swap(lo, lt); // the pivots move between the parts, to their final places
            a.Swap(hi, gt);
            a.Mark(lo, "idle");
            a.Mark(hi, "idle");
            a.Mark(lt, "done");
            a.Mark(gt, "done");
            Sort(a, t, lo, lt - 1);
            Sort(a, t, lt + 1, gt - 1);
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
