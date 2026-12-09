// Maximum subarray by divide and conquer: the best run lies in the left half, the right half, or across the middle.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public static class MaximumSubarrayDivideAndConquer
{
    /// <summary>A run a[Start..End] and its sum.</summary>
    public readonly record struct Window(int Start, int End, int Sum);

    /// <summary>Return the run of a with the largest sum of any non-empty run.</summary>
    public static Window MaxSubarray(TracedArray a, Tracer t)
    {
        Window best = BestIn(a, t, 0, a.Length - 1);
        a.Range("subarray", 0, -1);
        a.Range("crossing", 0, -1);
        a.Range("best", best.Start, best.End);
        for (int i = best.Start; i <= best.End; i++)
        {
            a.Mark(i, "path");
        }
        t.Set("best sum", best.Sum);
        return best;
    }

    /// <summary>The run with the largest sum inside a[lo..hi].</summary>
    private static Window BestIn(TracedArray a, Tracer t, int lo, int hi)
    {
        t.Enter("best", [("lo", lo), ("hi", hi)]);
        a.Range("subarray", lo, hi);
        if (lo == hi)
        {
            var single = new Window(lo, lo, a.Get(lo)); // one value: the only run there is
            t.Exit();
            return single;
        }
        int mid = (lo + hi) / 2;
        Window left = BestIn(a, t, lo, mid);
        Window right = BestIn(a, t, mid + 1, hi);
        a.Range("subarray", lo, hi);
        Window crossing = BestCrossing(a, lo, mid, hi);
        t.Set("left best", left.Sum);
        t.Set("crossing best", crossing.Sum);
        t.Set("right best", right.Sum);
        Window answer = left; // on a tie, left beats crossing and crossing beats right
        if (crossing.Sum > answer.Sum)
        {
            answer = crossing;
        }
        if (right.Sum > answer.Sum)
        {
            answer = right;
        }
        a.Range("crossing", 0, -1);
        t.Exit();
        return answer;
    }

    /// <summary>The best run that contains both a[mid] and a[mid + 1]: the best end leftwards plus the best end rightwards.</summary>
    private static Window BestCrossing(TracedArray a, int lo, int mid, int hi)
    {
        a.Pointer("mid", mid);
        int total = 0;
        int leftSum = 0;
        int start = mid;
        for (int i = mid; i >= lo; i--)
        {
            total += a.Get(i);
            if (i == mid || total > leftSum) // the run must hold a[mid], so its first sum always counts
            {
                leftSum = total;
                start = i;
                a.Range("crossing", start, mid);
            }
        }
        total = 0;
        int rightSum = 0;
        int end = mid + 1;
        for (int j = mid + 1; j <= hi; j++)
        {
            total += a.Get(j);
            if (j == mid + 1 || total > rightSum)
            {
                rightSum = total;
                end = j;
                a.Range("crossing", start, end);
            }
        }
        a.Pointer("mid", -1);
        return new Window(start, end, leftSum + rightSum);
    }

    public static void Run(JsonElement input, Tracer t) => MaxSubarray(t.Array("values", input.GetProperty("values")), t);
}
