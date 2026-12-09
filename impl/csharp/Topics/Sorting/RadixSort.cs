// LSD radix sort in base 10: a stable counting sort on each digit, least significant first.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class RadixSort
{
    private const int Base = 10;

    /// <summary>Sort a, whose values must all be integers in 0..largest.</summary>
    public static void Sort(TracedArray a, Tracer t, int largest)
    {
        TracedArray count = t.Array("count", new int[Base]);
        TracedArray output = t.Array("output", new int[a.Length]);
        int place = 1; // 1 selects the ones digit, 10 the tens, 100 the hundreds, ...
        while (place <= largest)
        {
            t.Set("place", place);
            SortByDigit(a, count, output, place);
            place *= Base;
        }
        for (int i = 0; i < a.Length; i++)
        {
            a.Mark(i, "done");
        }
    }

    /// <summary>
    /// Reorder a by one decimal digit, keeping values with the same digit in their current order.
    /// </summary>
    private static void SortByDigit(TracedArray a, TracedArray count, TracedArray output, int place)
    {
        int n = a.Length;
        for (int i = 0; i < n; i++) // count how many values have each digit
        {
            int d = a.Get(i) / place % Base;
            count.Set(d, count.Get(d) + 1);
        }
        int start = 0;
        for (int d = 0; d < Base; d++) // turn each count into the position where that digit's block starts
        {
            int occurrences = count.Get(d);
            count.Set(d, start);
            start += occurrences;
        }
        for (int i = 0; i < n; i++) // place each value at the next free position of its digit's block
        {
            int v = a.Get(i);
            int d = v / place % Base;
            int position = count.Get(d);
            output.Set(position, v);
            output.Mark(position, "visited");
            count.Set(d, position + 1);
        }
        for (int i = 0; i < n; i++) // copy back
        {
            a.Set(i, output.Get(i));
            output.Mark(i, "idle");
        }
        for (int d = 0; d < Base; d++) // clear the counts for the next digit
        {
            count.Set(d, 0);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedArray a = t.Array("a", input.GetProperty("values"));
        Sort(a, t, a.ToArray().DefaultIfEmpty(0).Max());
    }
}
