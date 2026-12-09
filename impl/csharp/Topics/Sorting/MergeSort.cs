// Top-down merge sort with one auxiliary array.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class MergeSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        TracedArray aux = t.Array("aux", a.ToArray()); // scratch space: each merge overwrites the part it uses
        Sort(a, aux, t, 0, a.Length - 1);
        a.Range("subarray", 0, -1);
        aux.Range("left run", 0, -1);
        aux.Range("right run", 0, -1);
        if (a.Length == 1)
        {
            a.Mark(0, "done");
        }
    }

    private static void Sort(TracedArray a, TracedArray aux, Tracer t, int lo, int hi)
    {
        t.Enter("sort", [("lo", lo), ("hi", hi)]);
        if (lo < hi)
        {
            int mid = lo + (hi - lo) / 2;
            Sort(a, aux, t, lo, mid);
            Sort(a, aux, t, mid + 1, hi);
            Merge(a, aux, lo, mid, hi);
        }
        t.Exit();
    }

    /// <summary>Merge the sorted runs a[lo..mid] and a[mid+1..hi] into one sorted run.</summary>
    private static void Merge(TracedArray a, TracedArray aux, int lo, int mid, int hi)
    {
        bool last = lo == 0 && hi == a.Length - 1; // the last merge puts every value in its final position
        a.Range("subarray", lo, hi);
        aux.Range("left run", lo, mid);
        aux.Range("right run", mid + 1, hi);
        for (int k = lo; k <= hi; k++)
        {
            aux.Set(k, a.Get(k));
        }
        int i = lo;
        int j = mid + 1;
        for (int k = lo; k <= hi; k++)
        {
            // Take from the right run only if its value is strictly smaller, so equal values keep their order.
            if (i > mid || (j <= hi && aux.Less(j, i)))
            {
                a.Set(k, aux.Get(j));
                j++;
            }
            else
            {
                a.Set(k, aux.Get(i));
                i++;
            }
            if (last)
            {
                a.Mark(k, "done");
            }
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
