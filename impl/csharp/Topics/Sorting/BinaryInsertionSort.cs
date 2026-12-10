// Binary insertion sort: find each value's place in the sorted prefix by binary search, then shift to make room.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class BinaryInsertionSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        int probes = 0; // comparisons made by the binary searches
        int shifts = 0; // values moved one place right
        int linear = 0; // comparisons plain insertion sort would have made, for contrast
        for (int i = 1; i < n; i++)
        {
            a.Range("prefix", 0, i); // a[0..i-1] is sorted; a[i] joins it
            a.Pointer("key", i);
            // Binary search a[0..i-1] for the first value larger than a[i]: the new value goes just before it,
            // after any equal values, which keeps the sort stable.
            int lo = 0;
            int hi = i;
            while (lo < hi)
            {
                a.Range("search", lo, hi - 1);
                int mid = lo + (hi - lo) / 2;
                a.Pointer("mid", mid);
                probes++;
                t.Set("probes", probes);
                if (a.Less(i, mid))
                {
                    hi = mid;
                }
                else
                {
                    lo = mid + 1;
                }
            }
            a.Pointer("mid", -1);
            a.Range("search", 0, -1);
            linear += i - lo + (lo > 0 ? 1 : 0); // one per larger value passed, and one to stop
            t.Set("comparisons by scanning", linear);
            // Shift a[lo..i-1] one place right and drop the held value into the gap.
            if (lo < i)
            {
                int key = a.Get(i);
                for (int j = i; j > lo; j--)
                {
                    int moved = a.Get(j - 1);
                    a.Set(j, moved);
                    shifts++;
                }
                t.Set("shifts", shifts);
                a.Set(lo, key);
            }
        }
        a.Pointer("key", -1);
        a.Range("prefix", 0, -1);
        for (int i = 0; i < n; i++)
        {
            a.Mark(i, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
