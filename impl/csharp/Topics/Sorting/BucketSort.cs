// Bucket sort: scatter the values into buckets that each cover part of the range, then sort each bucket.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class BucketSort
{
    /// <summary>
    /// Sort a, whose values must all be integers in 0..limit-1, using `count` buckets of equal width.
    /// </summary>
    public static void Sort(TracedArray a, Tracer t, int count, int limit)
    {
        int n = a.Length;
        TracedBuckets buckets = t.Buckets("buckets", count);

        t.Note("Scatter: each value goes into the bucket that covers its part of the range");
        for (int i = 0; i < n; i++)
        {
            int v = a.Get(i);
            int b = v * count / limit;
            t.Set("bucket", $"floor({v} * {count} / {limit}) = {b}");
            buckets.Put(b, v);
        }

        t.Note("Gather: empty the buckets in order into the array, and sort each one's stretch by insertion");
        int start = 0; // where the current bucket's values begin in the array
        for (int b = 0; b < count; b++)
        {
            int size = buckets.Size(b);
            if (size == 0)
            {
                continue;
            }
            int end = start + size - 1;
            a.Range("bucket", start, end);
            for (int i = start; i <= end; i++)
            {
                int v = buckets.PeekKey(b, 0);
                buckets.Remove(b, 0);
                a.Set(i, v);
            }
            InsertionSort(a, start, end);
            for (int i = start; i <= end; i++)
            {
                a.Mark(i, "done");
            }
            start = end + 1;
        }
        if (n > 0)
        {
            a.Range("bucket", 0, -1);
        }
    }

    /// <summary>Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it.</summary>
    public static void InsertionSort(TracedArray a, int lo, int hi)
    {
        for (int i = lo + 1; i <= hi; i++)
        {
            int j = i;
            while (j > lo && a.Less(j, j - 1))
            {
                a.Swap(j, j - 1);
                j--;
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedArray a = t.Array("a", input.GetProperty("values"));
        Sort(a, t, input.GetProperty("buckets").GetInt32(), input.GetProperty("limit").GetInt32());
    }
}
