// Timsort: find the runs that are already in order, then merge them, keeping the stack of runs balanced.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class Timsort
{
    /// <summary>A run: where it starts, and its length.</summary>
    private readonly record struct SortedRun(int Start, int Length);

    /// <summary>
    /// Sort a. Stable: equal values keep their order. Runs shorter than minRun are extended to it.
    /// CPython and Java choose minRun between 32 and 64 from the length of the array.
    /// </summary>
    public static void Sort(TracedArray a, Tracer t, int minRun)
    {
        int n = a.Length;
        TracedArray buffer = t.Array("buffer", new int[n]); // scratch space for merging, empty between merges
        buffer.Extent(0, n);
        // The stack: runs[0] is at the bottom and starts at index 0, each run starts where the one below ends.
        var runs = new List<SortedRun>();
        int lo = 0;
        if (n > 0)
        {
            a.Range("rest", 0, n - 1); // the part of the input that is not in a run yet
        }
        while (lo < n)
        {
            int length = CountRun(a, t, lo);
            a.Range(RunName(runs.Count), lo, lo + length - 1);
            int forced = Math.Min(minRun, n - lo);
            if (length < forced)
            {
                t.Note($"Only {length} in order: extend the run to {forced} values by insertion sort");
                a.Range(RunName(runs.Count), lo, lo + forced - 1);
                InsertionSort(a, lo, lo + forced - 1, lo + length);
                length = forced;
            }
            runs.Add(new SortedRun(lo, length));
            lo += length;
            a.Range("rest", lo, n - 1);
            t.Set("run lengths", Lengths(runs));
            MergeCollapse(a, buffer, t, runs);
        }
        if (runs.Count > 1)
        {
            t.Note("The input is used up: merge the runs that are left, from the top of the stack down");
        }
        while (runs.Count > 1)
        {
            int k = runs.Count - 2;
            if (k > 0 && runs[k - 1].Length < runs[k + 1].Length)
            {
                k--;
            }
            MergeAt(a, buffer, t, runs, k);
        }
        if (n > 0)
        {
            a.Range(RunName(0), 0, -1);
        }
        for (int i = 0; i < n; i++)
        {
            a.Mark(i, "done");
        }
    }

    /// <summary>
    /// Length of the run that starts at lo. A strictly falling run is reversed, so every run ends up rising.
    /// </summary>
    private static int CountRun(TracedArray a, Tracer t, int lo)
    {
        int n = a.Length;
        int hi = lo + 1;
        if (hi == n)
        {
            return 1;
        }
        if (a.Less(hi, lo))
        {
            // Falling. It must fall strictly: reversing a run that held equal values would swap their order.
            while (hi + 1 < n && a.Less(hi + 1, hi))
            {
                hi++;
            }
            t.Note($"Positions {lo} to {hi} fall strictly: reverse them to make a rising run");
            for (int i = lo, j = hi; i < j; i++, j--)
            {
                a.Swap(i, j);
            }
        }
        else
        {
            while (hi + 1 < n && !a.Less(hi + 1, hi))
            {
                hi++;
            }
        }
        return hi - lo + 1;
    }

    /// <summary>
    /// Sort a[lo..hi], given that a[lo..start-1] is sorted already. (Real Timsort finds each place by binary search.)
    /// </summary>
    private static void InsertionSort(TracedArray a, int lo, int hi, int start)
    {
        for (int i = start; i <= hi; i++)
        {
            int j = i;
            while (j > lo && a.Less(j, j - 1))
            {
                a.Swap(j - 1, j);
                j--;
            }
        }
    }

    /// <summary>
    /// Merge until, reading down the stack, each run is longer than the one above it
    /// and longer than the two above it together.
    /// </summary>
    private static void MergeCollapse(TracedArray a, TracedArray buffer, Tracer t, List<SortedRun> runs)
    {
        while (runs.Count > 1)
        {
            int k = runs.Count - 2; // runs[k] and runs[k + 1] are the top two
            int x = runs[k].Length;
            int y = runs[k + 1].Length;
            string reason;
            if (k > 0 && runs[k - 1].Length <= x + y)
            {
                int w = runs[k - 1].Length;
                reason = $"Lengths {w}, {x}, {y}: {w} is not more than {x} + {y}";
                if (w < y)
                {
                    k--; // merge the middle run into the shorter of its neighbours
                }
            }
            else if (k > 1 && runs[k - 2].Length <= runs[k - 1].Length + x)
            {
                int v = runs[k - 2].Length;
                int w = runs[k - 1].Length;
                reason = $"Lengths {v}, {w}, {x}: {v} is not more than {w} + {x}";
                if (w < y)
                {
                    k--;
                }
            }
            else if (x <= y)
            {
                reason = $"Lengths {x}, {y}: {x} is not more than {y}";
            }
            else
            {
                break;
            }
            t.Note($"{reason}. Merge the {RunName(k)} with the {RunName(k + 1)}");
            MergeAt(a, buffer, t, runs, k);
        }
    }

    /// <summary>
    /// Merge runs[k] with runs[k + 1], the run that follows it in the array, and close the gap in the stack.
    /// </summary>
    private static void MergeAt(TracedArray a, TracedArray buffer, Tracer t, List<SortedRun> runs, int k)
    {
        SortedRun left = runs[k];
        SortedRun right = runs[k + 1];
        Merge(a, buffer, left.Start, right.Start, right.Start + right.Length - 1);
        runs[k] = new SortedRun(left.Start, left.Length + right.Length);
        runs.RemoveAt(k + 1);
        a.Range(RunName(runs.Count), 0, -1);
        for (int i = k; i < runs.Count; i++)
        {
            a.Range(RunName(i), runs[i].Start, runs[i].Start + runs[i].Length - 1);
        }
        t.Set("run lengths", Lengths(runs));
    }

    /// <summary>
    /// Merge the sorted runs a[lo..mid-1] and a[mid..hi]: copy both into the buffer and write them back in order.
    /// </summary>
    private static void Merge(TracedArray a, TracedArray buffer, int lo, int mid, int hi)
    {
        int left = mid - lo;
        int count = hi - lo + 1;
        buffer.Range("left run", 0, left - 1);
        buffer.Range("right run", left, count - 1);
        for (int c = 0; c < count; c++)
        {
            buffer.Set(c, a.Get(lo + c));
        }
        int i = 0;
        int j = left;
        int k = lo;
        while (i < left) // once the left run is used up, what remains of the right run is already in place
        {
            // Take from the right run only if its value is strictly smaller, so equal values keep their order.
            if (j < count && buffer.Less(j, i))
            {
                a.Set(k, buffer.Get(j));
                j++;
            }
            else
            {
                a.Set(k, buffer.Get(i));
                i++;
            }
            k++;
        }
        buffer.Range("left run", 0, -1);
        buffer.Range("right run", 0, -1);
        buffer.Extent(0, buffer.Length);
    }

    /// <summary>What the run at this height of the stack is called on screen: "1st run" is the bottom one.</summary>
    private static string RunName(int depth)
    {
        string[] suffixes = ["st", "nd", "rd"];
        return $"{depth + 1}{(depth < 3 ? suffixes[depth] : "th")} run";
    }

    private static string Lengths(List<SortedRun> runs) => string.Join(", ", runs.Select(run => run.Length));

    public static void Run(JsonElement input, Tracer t) =>
        Sort(t.Array("a", input.GetProperty("values")), t, input.GetProperty("min_run").GetInt32());
}
