// Shellsort with Knuth's gap sequence (..., 40, 13, 4, 1).
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class Shellsort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        int gap = 1;
        while (gap < n / 3)
        {
            gap = 3 * gap + 1; // 1, 4, 13, 40, ...
        }
        while (gap >= 1)
        {
            t.Set("gap", gap);
            // Insertion sort, but comparing and swapping values `gap` positions apart.
            for (int i = gap; i < n; i++)
            {
                for (int j = i; j >= gap && a.Less(j, j - gap); j -= gap)
                {
                    a.Swap(j - gap, j);
                }
            }
            gap /= 3;
        }
        for (int i = 0; i < n; i++)
        {
            a.Mark(i, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
