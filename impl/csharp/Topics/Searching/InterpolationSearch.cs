// Interpolation search: guess where the target is from the values at the two ends.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class InterpolationSearch
{
    /// <summary>Return an index of target in the sorted array a, or -1 if it is absent.</summary>
    public static int Search(TracedArray a, Tracer t, int target)
    {
        t.Set("target", target);
        int lo = 0;
        int hi = a.Length - 1;
        a.Range("search", lo, hi);
        a.Pointer("lo", lo);
        a.Pointer("hi", hi);
        while (lo <= hi)
        {
            int low = a.Get(lo);
            int high = a.Get(hi);
            if (target < low || target > high)
            {
                break;
            }
            int probe;
            if (low == high)
            {
                probe = lo;  // every value left equals the target; also avoids dividing by zero
            }
            else
            {
                // The product can exceed the range of int, so it is computed in 64 bits.
                probe = lo + (int)((long)(target - low) * (hi - lo) / (high - low));
            }
            a.Pointer("probe", probe);
            int value = a.Get(probe);
            if (value == target)
            {
                a.Mark(probe, "path");
                return probe;
            }
            if (value < target)
            {
                lo = probe + 1;
                a.Pointer("lo", lo);
            }
            else
            {
                hi = probe - 1;
                a.Pointer("hi", hi);
            }
            a.Range("search", lo, hi);
        }
        a.Pointer("probe", -1);
        t.Note("The target is outside the values that remain: it is not in the array");
        return -1;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Search(t.Array("a", input.GetProperty("values")), t, input.GetProperty("target").GetInt32());
}
