// Cocktail shaker sort: bubble sort with passes in both directions, so small values travel as fast as large ones.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class CocktailShakerSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        int start = 0;
        int end = a.Length - 1; // everything outside start..end is in its final position
        int passes = 0;
        while (start < end)
        {
            a.Range("unsorted", start, end);
            bool swapped = false;
            for (int j = start; j < end; j++) // left to right: carry the largest value to the end
            {
                if (a.Less(j + 1, j))
                {
                    a.Swap(j, j + 1);
                    swapped = true;
                }
            }
            a.Mark(end, "done");
            end--;
            passes++;
            t.Set("passes", passes);
            if (!swapped || start == end)
            {
                break;
            }

            a.Range("unsorted", start, end);
            swapped = false;
            for (int j = end; j > start; j--) // right to left: carry the smallest value to the start
            {
                if (a.Less(j, j - 1))
                {
                    a.Swap(j - 1, j);
                    swapped = true;
                }
            }
            a.Mark(start, "done");
            start++;
            passes++;
            t.Set("passes", passes);
            if (!swapped)
            {
                break;
            }
        }
        a.Range("unsorted", 0, -1);
        for (int i = start; i <= end; i++) // no swap in the last pass: the rest is in order too
        {
            a.Mark(i, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
