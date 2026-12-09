// Selection sort: repeatedly move the smallest remaining value to the front.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class SelectionSort
{
    public static void Sort(TracedArray a)
    {
        int n = a.Length;
        for (int i = 0; i < n - 1; i++)
        {
            int smallest = i;
            a.Pointer("smallest", smallest);
            for (int j = i + 1; j < n; j++)
            {
                if (a.Less(j, smallest))
                {
                    smallest = j;
                    a.Pointer("smallest", smallest);
                }
            }
            a.Swap(i, smallest);
            a.Mark(i, "done");
        }
        a.Pointer("smallest", -1);
        if (n > 0)
        {
            a.Mark(n - 1, "done"); // the one value left is the largest
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")));
}
