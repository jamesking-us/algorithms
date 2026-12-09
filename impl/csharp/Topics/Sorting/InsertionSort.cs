// Insertion sort: grow a sorted prefix by sinking each new value into place.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class InsertionSort
{
    public static void Sort(TracedArray a)
    {
        int n = a.Length;
        for (int i = 1; i < n; i++)
        {
            a.Range("prefix", 0, i); // a[0..i-1] is sorted; a[i] joins it
            for (int j = i; j > 0 && a.Less(j, j - 1); j--)
            {
                a.Swap(j - 1, j);
            }
        }
        a.Range("prefix", 0, -1);
        for (int i = 0; i < n; i++)
        {
            a.Mark(i, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")));
}
