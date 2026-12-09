// Binary search: halve a sorted range until the target is found or nothing is left.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class BinarySearch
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
            int mid = lo + (hi - lo) / 2;
            a.Pointer("mid", mid);
            int value = a.Get(mid);
            if (value == target)
            {
                a.Mark(mid, "path");
                return mid;
            }
            if (value < target)
            {
                lo = mid + 1;
                a.Pointer("lo", lo);
            }
            else
            {
                hi = mid - 1;
                a.Pointer("hi", hi);
            }
            a.Range("search", lo, hi);
        }
        a.Pointer("mid", -1);
        t.Note("The search range is empty: the target is not in the array");
        return -1;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Search(t.Array("a", input.GetProperty("values")), t, input.GetProperty("target").GetInt32());
}
