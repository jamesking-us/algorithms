// Pancake sort: sort using only prefix reversals ("flips"), bringing the largest value to the top and then to the bottom.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class PancakeSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        int flips = 0;
        t.Set("flips", flips);
        for (int size = a.Length; size > 1; size--) // a[size..] is sorted and final
        {
            a.Range("stack", 0, size - 1);
            int largest = 0;
            a.Pointer("largest", largest);
            for (int i = 1; i < size; i++)
            {
                if (a.Less(largest, i))
                {
                    largest = i;
                    a.Pointer("largest", largest);
                }
            }
            a.Pointer("largest", -1);
            if (largest != size - 1)
            {
                if (largest != 0)
                {
                    Flip(a, largest); // the largest value to the front...
                    flips++;
                    t.Set("flips", flips);
                }
                Flip(a, size - 1); // ...and from there to the end of the stack
                flips++;
                t.Set("flips", flips);
            }
            a.Mark(size - 1, "done");
        }
        a.Range("stack", 0, -1);
        if (a.Length > 0)
        {
            a.Mark(0, "done");
        }
    }

    /// <summary>Reverse a[0..k], the only move allowed: a spatula under pancake k turns over everything above it.</summary>
    private static void Flip(TracedArray a, int k)
    {
        a.Range("flip", 0, k);
        int i = 0;
        int j = k;
        while (i < j)
        {
            a.Swap(i, j);
            i++;
            j--;
        }
        a.Range("flip", 0, -1);
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
