// Bubble sort, stopping early when a pass makes no swap.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class BubbleSort
{
    public static void Sort(TracedArray a)
    {
        int end = a.Length - 1; // everything after `end` is in its final position
        bool swapped = true;
        while (end > 0 && swapped)
        {
            swapped = false;
            for (int j = 0; j < end; j++)
            {
                if (a.Less(j + 1, j))
                {
                    a.Swap(j, j + 1);
                    swapped = true;
                }
            }
            a.Mark(end, "done");
            end--;
        }
        for (int i = end; i >= 0; i--) // no swap in the last pass: the rest is in order too
        {
            a.Mark(i, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")));
}
