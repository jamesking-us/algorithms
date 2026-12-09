// Cycle sort: write every value straight into its final place, following the cycles of the permutation.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class CycleSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        TracedArray item = t.Array("item", [0]); // the value in hand, on its way to its place
        item.Extent(0, 1); // empty for now
        int writes = 0; // writes into a
        t.Set("writes", writes);
        for (int start = 0; start < n - 1; start++)
        {
            int value = a.Get(start);
            int place = FindPlace(a, start, value);
            if (place == start)
            {
                a.Mark(start, "done"); // already where it belongs
                continue;
            }
            item.Set(0, value);
            a.Mark(start, "active"); // its slot is free until the cycle comes back round to it
            while (true)
            {
                int displaced = a.Get(place);
                while (displaced == value) // a copy is already there: step past it, so each copy gets a slot
                {
                    place++;
                    a.Pointer("place", place);
                    displaced = a.Get(place);
                }
                a.Set(place, value);
                a.Mark(place, "done");
                writes++;
                t.Set("writes", writes);
                if (place == start)
                {
                    item.Extent(0, 1); // the cycle is closed: nothing left in hand
                    break;
                }
                value = displaced;
                item.Set(0, value);
                place = FindPlace(a, start, value);
            }
        }
        a.Pointer("place", -1);
        if (n > 0)
        {
            a.Mark(n - 1, "done"); // the one value left is the largest
        }
    }

    /// <summary>The final position of `value`: `start` plus the number of smaller values after `start`.</summary>
    private static int FindPlace(TracedArray a, int start, int value)
    {
        int place = start;
        for (int i = start + 1; i < a.Length; i++)
        {
            if (a.Get(i) < value)
            {
                place++;
            }
        }
        a.Pointer("place", place);
        return place;
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
