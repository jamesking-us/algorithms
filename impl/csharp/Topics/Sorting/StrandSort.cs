// Strand sort: pull an increasing strand out of the input, merge it into the output, and repeat.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class StrandSort
{
    /// <summary>Sort a. Values not yet pulled stay packed at the front of a; the sorted output grows at its back.</summary>
    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        TracedArray strand = t.Array("strand", new int[n]);
        strand.Extent(0, n);
        int remaining = n; // a[0..remaining-1] is still unsorted
        int sortedFrom = n; // a[sortedFrom..n-1] is sorted
        int strands = 0;
        t.Note("Pull an increasing strand out of the unsorted front of a, then merge it into the sorted back");
        while (remaining > 0)
        {
            strands++;
            t.Set("strands", strands);
            int length = PullStrand(a, strand, remaining);
            remaining -= length;
            Merge(a, strand, length, sortedFrom);
            sortedFrom -= length;
        }
        for (int i = 0; i < n; i++)
        {
            a.Mark(i, "done");
        }
        a.Range("sorted", 0, -1);
    }

    /// <summary>
    /// Move an increasing strand out of a[0..remaining-1] into `strand`: the first value, then every
    /// value at least as large as the last one taken. The rest close up at the front. Returns its length.
    /// </summary>
    private static int PullStrand(TracedArray a, TracedArray strand, int remaining)
    {
        a.Pointer("read", 0);
        int first = a.Get(0);
        strand.Set(0, first);
        int length = 1;
        int last = first;
        int keep = 0; // values that stay are packed into a[0..keep-1]
        for (int i = 1; i < remaining; i++)
        {
            a.Pointer("read", i);
            int value = a.Get(i);
            if (value >= last)
            {
                strand.Set(length, value);
                length++;
                last = value;
            }
            else
            {
                if (keep != i)
                {
                    a.Set(keep, value);
                }
                keep++;
            }
        }
        a.Pointer("read", -1);
        a.Range("unsorted", 0, keep - 1);
        return length;
    }

    /// <summary>
    /// Merge the strand with the sorted a[sortedFrom..n-1] into a[sortedFrom-length..n-1], front to back.
    /// The slots just before the sorted part are free: exactly `length` values left the unsorted part.
    /// </summary>
    private static void Merge(TracedArray a, TracedArray strand, int length, int sortedFrom)
    {
        int n = a.Length;
        int k = sortedFrom - length; // next slot to fill
        int i = sortedFrom; // next sorted value
        int j = 0; // next strand value
        a.Range("sorted", k, n - 1);
        while (j < length) // once the strand is used up, the rest of the sorted part is already in place
        {
            int take = strand.Get(j);
            if (i < n)
            {
                int here = a.Get(i);
                if (here <= take)
                {
                    take = here;
                    i++;
                }
                else
                {
                    j++;
                }
            }
            else
            {
                j++;
            }
            a.Set(k, take);
            k++;
        }
        strand.Extent(0, strand.Length);
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
