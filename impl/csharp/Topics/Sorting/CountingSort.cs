// Counting sort: sort small non-negative integers without comparing them.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class CountingSort
{
    /// <summary>Sort a, whose values must all be integers in 0..k.</summary>
    public static void Sort(TracedArray a, Tracer t, int k)
    {
        int n = a.Length;
        TracedArray count = t.Array("count", new int[k + 1]);
        TracedArray output = t.Array("output", new int[n]);

        t.Note("Count how many times each value occurs");
        for (int i = 0; i < n; i++)
        {
            int v = a.Get(i);
            count.Set(v, count.Get(v) + 1);
        }

        t.Note("Turn each count into the position where that value's block starts");
        int start = 0;
        for (int v = 0; v <= k; v++)
        {
            int occurrences = count.Get(v);
            count.Set(v, start);
            start += occurrences;
        }

        t.Note("Place each value at the next free position of its block");
        for (int i = 0; i < n; i++)
        {
            int v = a.Get(i);
            int position = count.Get(v);
            output.Set(position, v);
            output.Mark(position, "done");
            count.Set(v, position + 1);
        }

        t.Note("Copy the sorted values back");
        for (int i = 0; i < n; i++)
        {
            a.Set(i, output.Get(i));
            a.Mark(i, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedArray a = t.Array("a", input.GetProperty("values"));
        Sort(a, t, a.ToArray().DefaultIfEmpty(0).Max());
    }
}
