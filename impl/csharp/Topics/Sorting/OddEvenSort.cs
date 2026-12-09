// Odd-even transposition sort: phases that compare disjoint neighbouring pairs, alternately starting at 0 and at 1.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class OddEvenSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        int quiet = 0; // phases in a row without a swap: after two, every neighbouring pair is in order
        for (int phase = 0; phase < n; phase++) // n phases always suffice
        {
            int first = phase % 2; // pairs (0,1), (2,3), ... then (1,2), (3,4), ...
            t.Set("phase", phase + 1);
            t.Set("pairs", first == 0 ? "(0,1), (2,3), ..." : "(1,2), (3,4), ...");
            bool swapped = false;
            // The pairs of one phase share no position, so they could all be compared at the same time.
            for (int i = first; i < n - 1; i += 2)
            {
                if (a.Less(i + 1, i))
                {
                    a.Swap(i, i + 1);
                    swapped = true;
                }
            }
            quiet = swapped ? 0 : quiet + 1;
            if (quiet == 2)
            {
                break;
            }
        }
        for (int i = 0; i < n; i++)
        {
            a.Mark(i, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
