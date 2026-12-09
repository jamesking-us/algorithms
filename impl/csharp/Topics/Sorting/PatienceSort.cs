// Patience sort: deal the values onto piles as in the card game, then merge the piles by their tops.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class PatienceSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        TracedBuckets piles = t.Buckets("piles", n); // never more piles than values; the top of a pile is its last entry
        int count = Deal(a, piles, t);
        Merge(a, piles, count, t);
    }

    /// <summary>Put each value on the leftmost pile whose top is at least as large. Returns the number of piles.</summary>
    private static int Deal(TracedArray a, TracedBuckets piles, Tracer t)
    {
        int n = a.Length;
        int count = 0;
        int[] topFrom = new int[n]; // for each pile, the position in a of the value now on top
        int[] before = new int[n]; // for each position, the top of the pile to the left when its value was dealt
        Array.Fill(topFrom, -1);
        Array.Fill(before, -1);
        t.Note("Deal: each value goes on the leftmost pile whose top is at least as large, or starts a new pile");
        for (int i = 0; i < n; i++)
        {
            a.Pointer("next", i);
            int value = a.Get(i);
            // Every pile's top is smaller than the top of the pile to its right, so binary search finds the pile.
            int lo = 0;
            int hi = count;
            while (lo < hi)
            {
                int mid = (lo + hi) / 2;
                int top = piles.Key(mid, piles.Size(mid) - 1);
                if (top < value)
                {
                    lo = mid + 1;
                }
                else
                {
                    hi = mid;
                }
            }
            piles.Put(lo, value);
            a.Mark(i, "visited");
            before[i] = lo > 0 ? topFrom[lo - 1] : -1;
            topFrom[lo] = i;
            if (lo == count)
            {
                count++;
                t.Set("pile count", count);
            }
        }
        a.Pointer("next", -1);
        if (count > 0)
        {
            // Following "the top to the left" back from the last pile spells out an increasing subsequence.
            t.Note($"Piles: {count}, the length of the longest increasing subsequence; one is marked");
            int i = topFrom[count - 1];
            while (i >= 0)
            {
                a.Mark(i, "path");
                i = before[i];
            }
        }
        return count;
    }

    /// <summary>Write the values back smallest first. Every pile is sorted with its smallest value on top.</summary>
    private static void Merge(TracedArray a, TracedBuckets piles, int count, Tracer t)
    {
        if (count == 0)
        {
            return;
        }
        t.Note("Merge: the smallest value left is on top of some pile; a priority queue of the tops finds it");
        TracedPriorityQueue tops = t.PriorityQueue("pile tops"); // entries are piles, ordered by their tops
        for (int p = 0; p < count; p++)
        {
            int top = piles.Key(p, piles.Size(p) - 1);
            tops.Push(p, top);
        }
        for (int k = 0; k < a.Length; k++)
        {
            int p = tops.Pop();
            int size = piles.Size(p);
            int value = piles.PeekKey(p, size - 1);
            piles.Remove(p, size - 1);
            a.Set(k, value);
            a.Mark(k, "done");
            if (size > 1)
            {
                int top = piles.Key(p, size - 2);
                tops.Push(p, top);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
