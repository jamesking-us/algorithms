// Jump search: jump ahead in blocks of about the square root of n, then scan one block.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class JumpSearch
{
    /// <summary>The largest r with r * r &lt;= n, counted up exactly so every language agrees.</summary>
    public static int IntegerSqrt(int n)
    {
        int r = 0;
        while ((r + 1) * (r + 1) <= n)
        {
            r++;
        }
        return r;
    }

    /// <summary>How many elements binary search would read to find target, untraced, for comparison.</summary>
    private static int BinarySearchProbes(TracedArray a, int target)
    {
        int lo = 0;
        int hi = a.Length - 1;
        int probes = 0;
        while (lo <= hi)
        {
            int mid = lo + (hi - lo) / 2;
            probes++;
            if (a.Peek(mid) == target)
            {
                break;
            }
            if (a.Peek(mid) < target)
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid - 1;
            }
        }
        return probes;
    }

    /// <summary>Return an index of target in the sorted array a, or -1 if it is absent.</summary>
    public static int Search(TracedArray a, Tracer t, int target)
    {
        t.Set("target", target);
        t.Set("binary search probes", BinarySearchProbes(a, target));
        int n = a.Length;
        if (n == 0)
        {
            return -1;
        }
        int step = Math.Max(IntegerSqrt(n), 1);
        t.Set("step", step);
        int probes = 0;

        // Jump: look at the last element of each block until it is not less than the target.
        int start = 0;
        int end = Math.Min(step, n);
        a.Range("block", start, end - 1);
        a.Pointer("jump", end - 1);
        probes++;
        t.Set("probes", probes);
        while (a.Get(end - 1) < target)
        {
            a.Mark(end - 1, "rejected"); // the whole block is smaller than the target
            start = end;
            if (start >= n)
            {
                a.Pointer("jump", -1);
                a.Range("block", 1, 0);
                t.Note("Every block ends below the target: it is not in the array");
                return -1;
            }
            end = Math.Min(start + step, n);
            a.Range("block", start, end - 1);
            a.Pointer("jump", end - 1);
            probes++;
            t.Set("probes", probes);
        }
        a.Pointer("jump", -1);

        // Scan: the target, if present, is in this block.
        for (int i = start; i < end; i++)
        {
            a.Pointer("scan", i);
            probes++;
            t.Set("probes", probes);
            int value = a.Get(i);
            if (value == target)
            {
                a.Mark(i, "path");
                return i;
            }
            if (value > target)
            {
                break;
            }
            a.Mark(i, "rejected");
        }
        a.Pointer("scan", -1);
        t.Note("The scan passed the target's place: it is not in the array");
        return -1;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Search(t.Array("a", input.GetProperty("values")), t, input.GetProperty("target").GetInt32());
}
