// Introsort: quicksort that counts how deep it has gone and hands a range to heapsort when that is too deep.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class Introsort
{
    private const int Small = 5; // a range shorter than this is finished by insertion sort; libraries use 16 to 32

    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        int limit = 2 * FloorLog2(n); // balanced quicksort needs about log2(n) levels; twice that means it is going badly
        t.Set("depth limit", limit);
        Sort(a, t, 0, n - 1, 0, limit);
        a.Range("subarray", 0, -1);
    }

    private static void Sort(TracedArray a, Tracer t, int lo, int hi, int depth, int limit)
    {
        t.Enter("sort", [("lo", lo), ("hi", hi), ("depth", depth)]);
        a.Range("subarray", lo, hi);
        if (hi - lo + 1 < Small)
        {
            InsertionSort(a, lo, hi);
        }
        else if (depth == limit)
        {
            t.Note($"Depth {depth} is the limit: quicksort stops here and heapsort finishes positions {lo} to {hi}");
            Heapsort(a, lo, hi);
        }
        else
        {
            int p = Partition(a, lo, hi);
            Sort(a, t, lo, p - 1, depth + 1, limit);
            Sort(a, t, p + 1, hi, depth + 1, limit);
        }
        t.Exit();
    }

    /// <summary>
    /// Partition a[lo..hi] around the median of its first, middle and last values; return the pivot's index.
    /// </summary>
    private static int Partition(TracedArray a, int lo, int hi)
    {
        int mid = lo + (hi - lo) / 2;
        // Put the three samples in order. Then a[lo] and a[hi] are already on the correct sides of the pivot, a[mid].
        if (a.Less(mid, lo))
        {
            a.Swap(lo, mid);
        }
        if (a.Less(hi, lo))
        {
            a.Swap(lo, hi);
        }
        if (a.Less(hi, mid))
        {
            a.Swap(mid, hi);
        }
        a.Swap(mid, hi - 1); // park the pivot beside the last value while the rest is partitioned
        a.Mark(hi - 1, "pivot");
        int i = lo + 1;
        for (int j = lo + 1; j < hi - 1; j++)
        {
            if (a.Less(j, hi - 1))
            {
                a.Swap(i, j);
                i++;
            }
        }
        a.Mark(hi - 1, "idle");
        a.Swap(i, hi - 1);
        a.Mark(i, "done");
        return i;
    }

    /// <summary>Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it.</summary>
    private static void InsertionSort(TracedArray a, int lo, int hi)
    {
        for (int i = lo + 1; i <= hi; i++)
        {
            int j = i;
            while (j > lo && a.Less(j, j - 1))
            {
                a.Swap(j - 1, j);
                j--;
            }
        }
        for (int i = lo; i <= hi; i++)
        {
            a.Mark(i, "done");
        }
    }

    /// <summary>
    /// Sort a[lo..hi] in O(n log n) whatever its order: build a max-heap there, then move its largest to the end.
    /// </summary>
    private static void Heapsort(TracedArray a, int lo, int hi)
    {
        int n = hi - lo + 1;
        a.Range("heap", lo, hi);
        for (int i = n / 2 - 1; i >= 0; i--)
        {
            SiftDown(a, lo, i, n);
        }
        for (int end = n - 1; end > 0; end--)
        {
            a.Swap(lo, lo + end);
            a.Mark(lo + end, "done");
            a.Range("heap", lo, lo + end - 1);
            SiftDown(a, lo, 0, end);
        }
        a.Range("heap", 0, -1);
        a.Mark(lo, "done");
    }

    /// <summary>
    /// Let the heap's value i sink until neither child is larger. The heap is a[lo..lo+n-1], with its root at lo.
    /// </summary>
    private static void SiftDown(TracedArray a, int lo, int i, int n)
    {
        while (2 * i + 1 < n)
        {
            int child = 2 * i + 1;
            if (child + 1 < n && a.Less(lo + child, lo + child + 1))
            {
                child++; // the larger of the two children
            }
            if (!a.Less(lo + i, lo + child))
            {
                break;
            }
            a.Swap(lo + i, lo + child);
            i = child;
        }
    }

    /// <summary>The largest k with 2^k &lt;= n, and 0 when n is 0.</summary>
    private static int FloorLog2(int n)
    {
        int k = 0;
        while (n > 1)
        {
            n /= 2;
            k++;
        }
        return k;
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
