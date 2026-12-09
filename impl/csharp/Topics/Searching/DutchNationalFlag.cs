// Dutch national flag: sort an array of 0s, 1s and 2s in one pass with three pointers.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class DutchNationalFlag
{
    /// <summary>Rearrange a, whose values are 0, 1 and 2, into all 0s, then all 1s, then all 2s.</summary>
    /// <remarks>
    /// a[0 .. low-1] holds 0s, a[low .. mid-1] holds 1s, a[mid .. high] is not yet looked at,
    /// and a[high+1 .. n-1] holds 2s.
    /// </remarks>
    public static void ThreeWayPartition(TracedArray a)
    {
        int low = 0;
        int mid = 0;
        int high = a.Length - 1;
        a.Range("unknown", mid, high);
        a.Pointer("low", low);
        a.Pointer("mid", mid);
        a.Pointer("high", high);
        while (mid <= high)
        {
            int value = a.Get(mid);
            if (value == 0)
            {
                a.Swap(low, mid); // the 0 joins the 0s; the 1 it displaces moves to the end of the 1s
                a.Mark(mid, "visited");
                a.Mark(low, "done");
                low++;
                mid++;
                a.Pointer("low", low);
                a.Pointer("mid", mid);
            }
            else if (value == 1)
            {
                a.Mark(mid, "visited");
                mid++;
                a.Pointer("mid", mid);
            }
            else
            {
                a.Swap(mid, high); // the 2 joins the 2s; what comes back is not yet looked at
                a.Mark(high, "done");
                high--;
                a.Pointer("high", high);
            }
            a.Range("unknown", mid, high);
        }
    }

    public static void Run(JsonElement input, Tracer t) => ThreeWayPartition(t.Array("a", input.GetProperty("values")));
}
