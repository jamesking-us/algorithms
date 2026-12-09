// Comb sort: bubble sort over values a gap apart, the gap shrinking by a factor of 1.3 until it is 1.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class CombSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        int gap = n;
        bool done = false;
        while (!done)
        {
            gap = gap * 10 / 13; // divide by 1.3, in integers so that every language agrees
            if (gap <= 1)
            {
                gap = 1;
                done = true; // with gap 1 this is bubble sort: a pass without a swap ends it
            }
            t.Set("gap", gap);
            for (int i = 0; i < n - gap; i++)
            {
                if (a.Less(i + gap, i))
                {
                    a.Swap(i, i + gap);
                    done = false;
                }
            }
        }
        for (int i = 0; i < n; i++)
        {
            a.Mark(i, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
