// Counting inversions: merge sort that also counts the pairs it finds out of order.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

/// <summary>Sorts an array by merge sort, adding up the inversions each merge uncovers.</summary>
public sealed class InversionCounter(TracedArray a, Tracer t)
{
    /// <summary>Scratch space: each merge overwrites the part it uses.</summary>
    public TracedArray Aux { get; } = t.Array("aux", a.ToArray());

    /// <summary>Inversions found so far.</summary>
    public long Total { get; private set; }

    /// <summary>Sort a[lo..hi], counting the inversions inside it.</summary>
    public void Sort(int lo, int hi)
    {
        t.Enter("sort", [("lo", lo), ("hi", hi)]);
        if (lo < hi)
        {
            int mid = (lo + hi) / 2;
            Sort(lo, mid);
            Sort(mid + 1, hi);
            Merge(lo, mid, hi);
        }
        t.Exit();
    }

    /// <summary>Merge the sorted runs a[lo..mid] and a[mid+1..hi], counting the pairs split between them that are out of order.</summary>
    private void Merge(int lo, int mid, int hi)
    {
        a.Range("subarray", lo, hi);
        Aux.Range("left run", lo, mid);
        Aux.Range("right run", mid + 1, hi);
        for (int k = lo; k <= hi; k++)
        {
            Aux.Set(k, a.Get(k));
        }
        int i = lo;
        int j = mid + 1;
        long before = Total;
        for (int k = lo; k <= hi; k++)
        {
            if (i > mid || (j <= hi && Aux.Less(j, i)))
            {
                if (i <= mid)
                {
                    // The right value is smaller than every value still waiting in the left run.
                    // It stood behind each of them, so each one makes an inversion with it.
                    Aux.Range("greater and before it", i, mid);
                    Total += mid - i + 1;
                    t.Set("inversions", Total);
                }
                a.Set(k, Aux.Get(j));
                j++;
            }
            else
            {
                a.Set(k, Aux.Get(i));
                i++;
            }
        }
        if (Total > before)
        {
            Aux.Range("greater and before it", 0, -1);
        }
    }
}

public static class CountingInversions
{
    /// <summary>Sort a and return the number of pairs i &lt; j with a[i] &gt; a[j] it had before.</summary>
    public static long Count(TracedArray a, Tracer t)
    {
        var counter = new InversionCounter(a, t);
        t.Set("inversions", 0);
        counter.Sort(0, a.Length - 1);
        a.Range("subarray", 0, -1);
        counter.Aux.Range("left run", 0, -1);
        counter.Aux.Range("right run", 0, -1);
        return counter.Total;
    }

    public static void Run(JsonElement input, Tracer t) => Count(t.Array("values", input.GetProperty("values")), t);
}
