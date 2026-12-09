// Lower and upper bound: where a run of equal values starts and ends in a sorted array.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class LowerAndUpperBound
{
    /// <summary>Return the first index whose value is not less than target (a.Length if none).</summary>
    public static int LowerBound(TracedArray a, int target)
    {
        int lo = 0;
        int hi = a.Length;
        a.Range("search", lo, hi - 1);
        a.Pointer("lo", lo);
        a.Pointer("hi", hi);
        while (lo < hi)
        {
            int mid = lo + (hi - lo) / 2;
            a.Pointer("mid", mid);
            if (a.Get(mid) < target)
            {
                lo = mid + 1;
                a.Pointer("lo", lo);
            }
            else
            {
                hi = mid;
                a.Pointer("hi", hi);
            }
            a.Range("search", lo, hi - 1);
        }
        a.Pointer("mid", -1);
        return lo;
    }

    /// <summary>Return the first index whose value is greater than target (a.Length if none).</summary>
    public static int UpperBound(TracedArray a, int target)
    {
        int lo = 0;
        int hi = a.Length;
        a.Range("search", lo, hi - 1);
        a.Pointer("lo", lo);
        a.Pointer("hi", hi);
        while (lo < hi)
        {
            int mid = lo + (hi - lo) / 2;
            a.Pointer("mid", mid);
            if (a.Get(mid) <= target)
            {
                lo = mid + 1;
                a.Pointer("lo", lo);
            }
            else
            {
                hi = mid;
                a.Pointer("hi", hi);
            }
            a.Range("search", lo, hi - 1);
        }
        a.Pointer("mid", -1);
        return lo;
    }

    /// <summary>Return (lower, upper): the values equal to target are exactly a[lower .. upper-1].</summary>
    public static (int Lower, int Upper) EqualRange(TracedArray a, Tracer t, int target)
    {
        t.Set("target", target);
        t.Note("Lower bound: find the first value that is not less than the target");
        int lower = LowerBound(a, target);
        a.Pointer("lower", lower);
        t.Note("Upper bound: find the first value that is greater than the target");
        int upper = UpperBound(a, target);
        a.Pointer("upper", upper);
        a.Pointer("lo", -1);
        a.Pointer("hi", -1);
        t.Set("count", upper - lower);
        for (int i = lower; i < upper; i++)
        {
            a.Mark(i, "path");
        }
        if (lower == upper)
        {
            t.Note("The target is absent: both bounds are the position where it would be inserted");
        }
        return (lower, upper);
    }

    public static void Run(JsonElement input, Tracer t) =>
        EqualRange(t.Array("a", input.GetProperty("values")), t, input.GetProperty("target").GetInt32());
}
