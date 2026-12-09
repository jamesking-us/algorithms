// Bitonic sort: a sorting network. It compares the same pairs of positions in the same order whatever the values are.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class BitonicSort
{
    /// <summary>Sort a, whose length must be a power of two.</summary>
    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        int stages = 0; // log2(n)
        while ((2 << stages) <= n)
        {
            stages++;
        }
        t.Set("comparators", n * stages * (stages + 1) / 4); // the size of the network: it depends on n alone
        int size = 2;
        for (int stage = 1; stage <= stages; stage++)
        {
            if (size < n)
            {
                t.Note($"Stage {stage}: merge bitonic sequences of length {size}, into rising and falling order in turn");
            }
            else
            {
                t.Note($"Stage {stage}: merge the bitonic sequence of length {size} into rising order");
            }
            for (int lo = 0; lo < n; lo += size)
            {
                // Neighbouring blocks are sorted in opposite directions, so that together they rise and
                // then fall: a bitonic sequence for the next stage. The last stage has one block, rising.
                BitonicMerge(a, lo, size, lo / size % 2 == 0);
            }
            size *= 2;
        }
        if (n > 1)
        {
            a.Range("bitonic sequence", 0, -1);
        }
        for (int i = 0; i < n; i++)
        {
            a.Mark(i, "done");
        }
    }

    /// <summary>
    /// Sort a[lo..lo+size-1], which rises and then falls (or falls and then rises), into the given order.
    /// </summary>
    private static void BitonicMerge(TracedArray a, int lo, int size, bool rising)
    {
        a.Range("bitonic sequence", lo, lo + size - 1);
        for (int half = size / 2; half >= 1; half /= 2)
        {
            // Compare each value with the one `half` further on. Afterwards each stretch of `half` values is
            // bitonic again, and no value is on the wrong side of the boundary between two stretches.
            for (int start = lo; start < lo + size; start += 2 * half)
            {
                for (int i = start; i < start + half; i++)
                {
                    CompareExchange(a, i, i + half, rising);
                }
            }
        }
    }

    /// <summary>
    /// One comparator, for i &lt; j: put the smaller of a[i] and a[j] first if rising, the larger first if not.
    /// </summary>
    private static void CompareExchange(TracedArray a, int i, int j, bool rising)
    {
        if (rising)
        {
            if (a.Less(j, i))
            {
                a.Swap(i, j);
            }
        }
        else
        {
            if (a.Less(i, j))
            {
                a.Swap(i, j);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
