// Bead sort (gravity sort): each value is a row of beads on vertical rods; let the beads fall and read the rows.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class BeadSort
{
    private const string Bead = "●";

    /// <summary>Sort a, whose values are non-negative and at most the number of rods (beads.Cols).</summary>
    public static void Sort(TracedArray a, TracedGrid beads, Tracer t)
    {
        int n = a.Length;
        int rods = beads.Cols;
        // Thread the beads: row i holds a[i] beads, pushed against the left.
        t.Note("Thread a[i] beads onto row i, one on each of the first a[i] rods");
        var held = new bool[n, rods]; // held[r, c]: is there a bead at row r on rod c?
        for (int i = 0; i < n; i++)
        {
            int value = a.Get(i);
            for (int c = 0; c < value; c++)
            {
                beads.SetText(i, c, Bead);
                held[i, c] = true;
            }
        }
        // Let the beads fall: on every rod they slide down and pile up at the bottom.
        t.Note("Let the beads fall: on each rod they slide down and pile up from the bottom row");
        for (int c = 0; c < rods; c++)
        {
            t.Set("rod", c + 1);
            int count = 0;
            for (int r = 0; r < n; r++)
            {
                if (held[r, c])
                {
                    count++;
                }
            }
            t.Set("beads on the rod", count);
            for (int r = 0; r < n; r++)
            {
                bool below = r >= n - count; // after the fall the bottom `count` rows of the rod hold a bead
                if (held[r, c] && !below)
                {
                    beads.Clear(r, c);
                }
                else if (below && !held[r, c])
                {
                    beads.SetText(r, c, Bead);
                }
                held[r, c] = below;
            }
        }
        t.Set("rod", null);
        t.Set("beads on the rod", null);
        // Read the rows from the top: each row now holds the next smallest value.
        t.Note("Read the rows from the top: count the beads in each");
        for (int r = 0; r < n; r++)
        {
            int count = 0;
            while (count < rods && held[r, count])
            {
                count++;
            }
            a.Set(r, count);
            a.Mark(r, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        int rods = values.Length == 0 ? 0 : values.Max();
        TracedArray a = t.Array("a", values);
        TracedGrid beads = t.Table("beads",
            Enumerable.Range(0, values.Length).Select(i => i.ToString()).ToList(),
            Enumerable.Range(1, rods).Select(c => c.ToString()).ToList());
        Sort(a, beads, t);
    }
}
