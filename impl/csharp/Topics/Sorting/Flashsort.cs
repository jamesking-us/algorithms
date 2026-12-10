// Flashsort: guess each value's class from where it lies between the minimum and maximum, move every value
// into its class's block by following cycles, then finish with insertion sort.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class Flashsort
{
    /// <summary>
    /// Sort a into rising order with m = classes.Cols classes. Row 0 of `classes` counts the values in
    /// each class; row 1 then holds the end of each class's block, which moves down as the block fills.
    /// </summary>
    public static void Sort(TracedArray a, TracedGrid classes, Tracer t)
    {
        int n = a.Length;
        int m = classes.Cols;
        if (n < 2)
        {
            return;
        }
        // 1. Find the smallest and the largest value.
        int loAt = 0;
        int hiAt = 0;
        a.Pointer("min", 0);
        a.Pointer("max", 0);
        for (int i = 1; i < n; i++)
        {
            if (a.Less(i, loAt))
            {
                loAt = i;
                a.Pointer("min", i);
            }
            if (a.Less(hiAt, i))
            {
                hiAt = i;
                a.Pointer("max", i);
            }
        }
        int low = a.Get(loAt);
        int high = a.Get(hiAt);
        a.Pointer("min", -1);
        a.Pointer("max", -1);
        if (low == high)
        {
            t.Note("Every value is the same: nothing to do");
            return;
        }

        // Linear interpolation: the minimum is in class 0, the maximum in class m - 1.
        int Klass(int value) => (m - 1) * (value - low) / (high - low);

        // 2. Count the values in each class.
        t.Note($"Class of v = {m - 1} * (v - {low}) / ({high} - {low}), rounded down");
        for (int c = 0; c < m; c++)
        {
            classes.Set(0, c, 0);
        }
        for (int i = 0; i < n; i++)
        {
            int value = a.Get(i);
            int c = Klass(value);
            int count = classes.Get(0, c);
            classes.Set(0, c, count + 1);
        }
        // 3. Prefix sums: the block for class k ends just before position end[k].
        t.Note("Add up the counts: each class's block ends where the next one begins");
        int total = 0;
        for (int c = 0; c < m; c++)
        {
            int count = classes.Get(0, c);
            total += count;
            classes.Set(1, c, total);
        }
        // 4. Permute in cycles. Take a value, drop it at the top of its class's block, pick up what was there,
        //    and carry on until the cycle comes back to where it started.
        t.Note("Move each value into its class's block, carrying the value it displaces onwards");
        a.Swap(0, hiAt); // the maximum goes first, so the first cycle starts from a value of class m - 1
        int moves = 0;
        int start = 0;
        int k = m - 1;
        while (moves < n - 1)
        {
            // A position at or past the end of its value's block has been filled already: move on to one that is not.
            while (start > classes.Value(1, k) - 1)
            {
                start++;
                k = Klass(a.Get(start));
            }
            a.Pointer("cycle", start);
            int flash = a.Get(start);
            while (start != classes.Value(1, k))
            {
                t.Set("carrying", flash);
                k = Klass(flash);
                int slot = classes.Get(1, k) - 1;
                classes.Set(1, k, slot);
                a.Pointer("slot", slot);
                int held = a.Get(slot);
                a.Set(slot, flash);
                flash = held;
                moves++;
            }
            t.Set("carrying", null); // the cycle closed: the value left in hand was the one it started from
            a.Pointer("slot", -1);
        }
        a.Pointer("cycle", -1);
        // 5. Each value is now in its class's block; insertion sort puts each block in order.
        t.Note("Every value is in its class's block: insertion sort finishes the job");
        for (int i = 1; i < n; i++)
        {
            a.Range("insertion sort", 0, i);
            int j = i;
            while (j > 0 && a.Less(j, j - 1))
            {
                a.Swap(j - 1, j);
                j--;
            }
        }
        a.Range("insertion sort", 0, -1);
        for (int i = 0; i < n; i++)
        {
            a.Mark(i, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int m = input.GetProperty("classes").GetInt32();
        TracedArray a = t.Array("a", input.GetProperty("values"));
        TracedGrid classes = t.Table("classes", ["count", "end"], Enumerable.Range(0, m).Select(k => k.ToString()).ToList());
        Sort(a, classes, t);
    }
}
