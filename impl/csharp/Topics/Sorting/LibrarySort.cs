// Library sort (gapped insertion sort): keep gaps between the shelved values, so an insertion rarely has to shift far.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class LibrarySort
{
    /// <summary>
    /// Sort a, using a one-row shelf of 2n slots. After 1, 2, 4, 8, ... insertions the shelved values are
    /// spread out again with a gap before each, so that later insertions find room nearby.
    /// </summary>
    public static void Sort(TracedArray a, TracedGrid shelf, Tracer t)
    {
        int n = a.Length;
        var full = new bool[shelf.Cols]; // which slots of the shelf hold a value
        int end = 0; // slots from `end` on are all empty
        int shifts = 0; // values moved one slot right to make room
        for (int i = 0; i < n; i++)
        {
            if (i > 0 && (i & (i - 1)) == 0)
            {
                end = Rebalance(shelf, t, full, i);
            }
            a.Pointer("next", i);
            int x = a.Get(i);
            t.Set("inserting", x);
            int slot = Search(shelf, t, full, end, x);
            int moved = Place(shelf, full, slot, x);
            if (moved > 0)
            {
                shifts += moved;
                t.Set("shifts", shifts);
            }
            end = Math.Max(end, slot + 1);
            while (end < shelf.Cols && full[end])
            {
                end++;
            }
            a.Mark(i, "visited");
        }
        a.Pointer("next", -1);
        t.Set("inserting", null);
        // Take the values off the shelf in order, skipping the gaps.
        t.Note("Take the values off the shelf from left to right, skipping the gaps");
        int k = 0;
        for (int s = 0; s < shelf.Cols; s++)
        {
            if (full[s])
            {
                int value = shelf.Get(0, s);
                a.Set(k, value);
                a.Mark(k, "done");
                k++;
            }
        }
    }

    /// <summary>
    /// Spread the `count` shelved values over the first 2 * count slots: value r goes to slot 2r + 1.
    /// No value ever sits to the right of its new slot, so moving them from the right end leftwards never
    /// overwrites a value that has not moved yet. Returns the new end of the used part.
    /// </summary>
    private static int Rebalance(TracedGrid shelf, Tracer t, bool[] full, int count)
    {
        t.Note($"Shelved so far: {count}. Spread the shelf out, with a gap before each value");
        var slots = new List<int>();
        for (int s = 0; s < full.Length; s++)
        {
            if (full[s])
            {
                slots.Add(s);
            }
        }
        for (int r = count - 1; r >= 0; r--)
        {
            int oldSlot = slots[r];
            int newSlot = 2 * r + 1;
            if (oldSlot != newSlot)
            {
                int value = shelf.Get(0, oldSlot);
                shelf.Clear(0, oldSlot);
                full[oldSlot] = false;
                shelf.Set(0, newSlot, value);
                full[newSlot] = true;
            }
        }
        return 2 * count;
    }

    /// <summary>
    /// Binary search the gapped shelf[0..end-1] for the slot that x goes in, after any equal values.
    /// Every value left of `lo` is at most x and every value from `hi` on is larger. A probe that lands in a
    /// gap walks right to the nearest value; if there is none before `hi`, the gaps can all be skipped.
    /// </summary>
    private static int Search(TracedGrid shelf, Tracer t, bool[] full, int end, int x)
    {
        int lo = 0;
        int hi = end;
        while (lo < hi)
        {
            t.Set("search", $"slots {lo} to {hi - 1}");
            int mid = lo + (hi - lo) / 2;
            int probe = mid;
            while (probe < hi && !full[probe])
            {
                shelf.Get(0, probe); // an empty slot: look one further right
                probe++;
            }
            if (probe == hi)
            {
                hi = mid; // only gaps from mid to hi
            }
            else if (shelf.Get(0, probe) <= x)
            {
                lo = probe + 1;
            }
            else
            {
                hi = mid;
            }
        }
        t.Set("search", null);
        return lo;
    }

    /// <summary>
    /// Put x into the gap at `slot`, or just before it; if both are taken, shift the run that starts at
    /// `slot` one place right, into the first gap after it. Returns the number of values shifted.
    /// </summary>
    private static int Place(TracedGrid shelf, bool[] full, int slot, int x)
    {
        if (!full[slot])
        {
            shelf.Set(0, slot, x);
            full[slot] = true;
            return 0;
        }
        if (slot > 0 && !full[slot - 1])
        {
            shelf.Set(0, slot - 1, x);
            full[slot - 1] = true;
            return 0;
        }
        int gap = slot;
        while (full[gap])
        {
            gap++;
        }
        for (int s = gap; s > slot; s--)
        {
            int moved = shelf.Get(0, s - 1);
            shelf.Set(0, s, moved);
        }
        full[gap] = true;
        shelf.Set(0, slot, x);
        return gap - slot;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedArray a = t.Array("a", input.GetProperty("values"));
        TracedGrid shelf = t.Table("shelf", ["shelf"], Enumerable.Range(0, 2 * a.Length).Select(s => s.ToString()).ToList());
        Sort(a, shelf, t);
    }
}
