// Median of medians: selection in linear time in the worst case, by choosing a pivot that cannot be bad.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class MedianOfMedians
{
    /// <summary>
    /// Return the k-th smallest value, counting from k = 0 for the minimum.
    /// Rearranges a so that the answer is at index k. Requires 0 &lt;= k &lt; a.Length.
    /// </summary>
    public static int Find(TracedArray a, Tracer t, int k)
    {
        t.Set("k", k);
        a.Pointer("k", k);
        Select(a, t, 0, a.Length - 1, k);
        a.Range("search", k, k);
        int answer = a.Get(k);
        a.Mark(k, "path");
        return answer;
    }

    /// <summary>Rearrange a[lo..hi] so that a[k] holds the value that sorting the range would put there.</summary>
    private static void Select(TracedArray a, Tracer t, int lo, int hi, int k)
    {
        t.Enter("select", [("lo", lo), ("hi", hi), ("k", k)]);
        a.Range("search", lo, hi);
        if (hi - lo < 5)
        {
            InsertionSort(a, lo, hi);
        }
        else
        {
            int pivot = MedianOfGroupMedians(a, t, lo, hi);
            a.Range("search", lo, hi);
            var (lt, gt) = Partition(a, lo, hi, pivot);
            t.Note($"Pivot {a.Peek(lt)}: {lt - lo} of the {hi - lo + 1} values are smaller and {hi - gt} are larger");
            if (k < lt)
            {
                Select(a, t, lo, lt - 1, k);
            }
            else if (k > gt)
            {
                Select(a, t, gt + 1, hi, k);
            }
        }
        t.Exit();
    }

    /// <summary>Find a pivot for a[lo..hi] that is certain to be near the middle; return its index.</summary>
    private static int MedianOfGroupMedians(TracedArray a, Tracer t, int lo, int hi)
    {
        // Sort each group of five (the last may be shorter): its median is then its middle value.
        for (int start = lo; start <= hi; start += 5)
        {
            int end = Math.Min(start + 4, hi);
            a.Range("group", start, end);
            InsertionSort(a, start, end);
            a.Mark((start + end) / 2, "active");
        }
        a.Range("group", 0, -1);
        // Gather the medians at the front of the range.
        int count = 0;
        for (int start = lo; start <= hi; start += 5)
        {
            int median = (start + Math.Min(start + 4, hi)) / 2;
            a.Mark(median, "idle");
            a.Swap(lo + count, median);
            count++;
        }
        a.Range("row of medians", lo, lo + count - 1);
        // Their median is found by this same algorithm, on a fifth as many values.
        int middle = lo + (count - 1) / 2;
        Select(a, t, lo, lo + count - 1, middle);
        if (count > 5) // that call partitioned: its marks are true of the medians, not of this range
        {
            for (int i = lo; i < lo + count; i++)
            {
                a.Mark(i, "idle");
            }
        }
        a.Range("row of medians", 0, -1);
        return middle;
    }

    /// <summary>
    /// Split a[lo..hi] three ways around the value at index pivot.
    /// Returns (lt, gt): a[lo..lt-1] is smaller than the pivot, a[lt..gt] equals it, a[gt+1..hi] is larger.
    /// </summary>
    private static (int Lt, int Gt) Partition(TracedArray a, int lo, int hi, int pivot)
    {
        a.Swap(pivot, hi); // park the pivot at the end while the others are split
        a.Mark(hi, "pivot");
        // Throughout the loop:
        //   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi-1] > pivot.
        int lt = lo;
        int i = lo;
        int gt = hi - 1;
        while (i <= gt)
        {
            if (a.Less(i, hi))
            {
                a.Swap(lt, i);
                lt++;
                i++;
            }
            else if (a.Less(hi, i))
            {
                a.Swap(i, gt);
                gt--;
            }
            else
            {
                i++;
            }
        }
        gt++;
        a.Swap(gt, hi); // the pivot joins the values equal to it
        a.Mark(hi, "idle");
        for (int j = lt; j <= gt; j++)
        {
            a.Mark(j, "done");
        }
        return (lt, gt);
    }

    /// <summary>Sort a[lo..hi], at most five values.</summary>
    private static void InsertionSort(TracedArray a, int lo, int hi)
    {
        for (int i = lo + 1; i <= hi; i++)
        {
            for (int j = i; j > lo && a.Less(j, j - 1); j--)
            {
                a.Swap(j - 1, j);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t) =>
        Find(t.Array("a", input.GetProperty("values")), t, input.GetProperty("k").GetInt32());
}
