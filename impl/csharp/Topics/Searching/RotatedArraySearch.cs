// Search in a rotated sorted array: binary search, deciding at each step which half is still in sorted order.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class RotatedArraySearch
{
    /// <summary>Return the index of target in a, or -1 if it is absent.</summary>
    /// <remarks>a is a rising array of distinct values that has been rotated: some prefix was moved to the end.</remarks>
    public static int Search(TracedArray a, Tracer t, int target)
    {
        t.Set("target", target);
        int lo = 0;
        int hi = a.Length - 1;
        a.Range("search", lo, hi);
        while (lo <= hi)
        {
            int oldLo = lo;
            int oldHi = hi;
            int mid = lo + (hi - lo) / 2;
            a.Pointer("mid", mid);
            int value = a.Get(mid);
            if (value == target)
            {
                a.Mark(mid, "path");
                a.Range("sorted half", 0, -1);
                return mid;
            }
            int first = a.Get(lo);
            if (first <= value)
            {
                // a[lo..mid] rises: the break, if any, is to the right of mid.
                a.Range("sorted half", lo, mid);
                if (first <= target && target < value)
                {
                    t.Note($"a[{lo}..{mid}] is sorted and {first} <= {target} < {value}: keep the left half");
                    hi = mid - 1;
                }
                else
                {
                    t.Note($"a[{lo}..{mid}] is sorted but {target} is not between {first} and {value}: keep the right half");
                    lo = mid + 1;
                }
            }
            else
            {
                // The break is in a[lo..mid], so a[mid..hi] rises.
                int last = a.Get(hi);
                a.Range("sorted half", mid, hi);
                if (value < target && target <= last)
                {
                    t.Note($"a[{mid}..{hi}] is sorted and {value} < {target} <= {last}: keep the right half");
                    lo = mid + 1;
                }
                else
                {
                    t.Note($"a[{mid}..{hi}] is sorted but {target} is not between {value} and {last}: keep the left half");
                    hi = mid - 1;
                }
            }
            for (int i = oldLo; i <= oldHi; i++)
            {
                if (i < lo || i > hi)
                {
                    a.Mark(i, "rejected");
                }
            }
            a.Range("search", lo, hi);
        }
        a.Pointer("mid", -1);
        a.Range("sorted half", 0, -1);
        t.Note("The search range is empty: the target is not in the array");
        return -1;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Search(t.Array("a", input.GetProperty("values")), t, input.GetProperty("target").GetInt32());
}
