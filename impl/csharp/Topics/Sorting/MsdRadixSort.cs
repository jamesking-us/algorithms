// MSD radix sort in base 10: split the values by leading digit, then sort each group by the next digit.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class MsdRadixSort
{
    private const int Base = 10;

    /// <summary>Sort a, whose values are integers in 0..largest. Shorter values have leading zeros.</summary>
    public static void Sort(TracedArray a, Tracer t, int largest)
    {
        TracedArray count = t.Array("count", new int[Base]);
        TracedArray aux = t.Array("aux", new int[a.Length]);
        int place = 1; // the place value of the leading digit of the largest value
        while (place <= largest / Base)
        {
            place *= Base;
        }
        Sort(a, count, aux, t, 0, a.Length - 1, place);
        a.Range("group", 0, -1);
    }

    /// <summary>Sort a[lo..hi], whose values agree on every digit above `place`.</summary>
    private static void Sort(TracedArray a, TracedArray count, TracedArray aux, Tracer t, int lo, int hi, int place)
    {
        if (lo > hi)
        {
            return;
        }
        a.Range("group", lo, hi);
        if (lo == hi || place == 0) // one value, or no digits left to tell them apart
        {
            for (int i = lo; i <= hi; i++)
            {
                a.Mark(i, "done");
            }
            return;
        }
        t.Enter("sort", [("lo", lo), ("hi", hi), ("place", place)]);
        for (int i = lo; i <= hi; i++) // count how many values have each digit
        {
            int d = a.Get(i) / place % Base;
            int seen = count.Get(d);
            count.Set(d, seen + 1);
        }
        int[] start = new int[Base + 1]; // where each digit's block starts, counted from lo; start[Base] is the end
        for (int d = 0; d < Base; d++) // turn each count into the position where that digit's block starts
        {
            int occurrences = count.Get(d);
            if (occurrences > 0)
            {
                count.Set(d, start[d]);
            }
            start[d + 1] = start[d] + occurrences;
        }
        for (int i = lo; i <= hi; i++) // place each value at the next free position of its digit's block
        {
            int v = a.Get(i);
            int d = v / place % Base;
            int position = count.Get(d);
            aux.Set(lo + position, v);
            count.Set(d, position + 1);
        }
        for (int i = lo; i <= hi; i++) // copy back
        {
            int v = aux.Get(i);
            a.Set(i, v);
        }
        for (int d = 0; d < Base; d++) // clear the counts for the next call
        {
            if (start[d + 1] > start[d])
            {
                count.Set(d, 0);
            }
        }
        for (int d = 0; d < Base; d++) // each block agrees on one more digit: sort it by the next one
        {
            Sort(a, count, aux, t, lo + start[d], lo + start[d + 1] - 1, place / Base);
        }
        t.Exit();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedArray a = t.Array("a", input.GetProperty("values"));
        Sort(a, t, a.ToArray().DefaultIfEmpty(0).Max());
    }
}
