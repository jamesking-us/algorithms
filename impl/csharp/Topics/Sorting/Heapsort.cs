// Heapsort: build a max-heap in the array, then repeatedly move its largest value to the end.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class Heapsort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        t.Note("Build a max-heap: sift down every parent, from the last one back to the root");
        a.Range("heap", 0, n - 1);
        for (int i = n / 2 - 1; i >= 0; i--)
        {
            SiftDown(a, i, n);
        }
        t.Note("Repeat: swap the largest value to the end of the heap, shrink the heap, repair it");
        for (int end = n - 1; end > 0; end--)
        {
            a.Swap(0, end);
            a.Mark(end, "done");
            a.Range("heap", 0, end - 1);
            SiftDown(a, 0, end);
        }
        a.Range("heap", 0, -1);
        if (n > 0)
        {
            a.Mark(0, "done");
        }
    }

    /// <summary>
    /// Let a[i] sink until neither child is larger. The heap is a[0..n-1]; i's children are 2i+1 and 2i+2.
    /// </summary>
    private static void SiftDown(TracedArray a, int i, int n)
    {
        while (2 * i + 1 < n)
        {
            int child = 2 * i + 1;
            if (child + 1 < n && a.Less(child, child + 1))
            {
                child++; // the larger of the two children
            }
            if (!a.Less(i, child))
            {
                break;
            }
            a.Swap(i, child);
            i = child;
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values"), "heap"), t);
}
