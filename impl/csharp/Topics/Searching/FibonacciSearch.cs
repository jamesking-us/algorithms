// Fibonacci search: split a sorted range at Fibonacci numbers, using only addition and subtraction.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class FibonacciSearch
{
    /// <summary>Return an index of target in the sorted array a, or -1 if it is absent.</summary>
    /// <remarks>
    /// fib, fib1 and fib2 are three consecutive Fibonacci numbers, fib = fib1 + fib2. The part
    /// still to search starts after offset and is fib long (it may run past the end).
    /// </remarks>
    public static int Search(TracedArray a, Tracer t, int target)
    {
        t.Set("target", target);
        int n = a.Length;
        int fib2 = 0;
        int fib1 = 1;
        int fib = fib2 + fib1;
        while (fib < n) // the smallest Fibonacci number that is at least n
        {
            fib2 = fib1;
            fib1 = fib;
            fib = fib2 + fib1;
        }
        Show(t, fib, fib1, fib2);
        int offset = -1;
        a.Range("search", 0, n - 1);

        while (fib > 1)
        {
            int i = Math.Min(offset + fib2, n - 1); // the probe: fib2 places into the range
            a.Pointer("probe", i);
            int value = a.Get(i);
            if (value == target)
            {
                a.Mark(i, "path");
                return i;
            }
            if (value < target)
            {
                // Keep the right part, fib1 long: step all three down by one.
                fib = fib1;
                fib1 = fib2;
                fib2 = fib - fib1;
                offset = i;
                a.Pointer("offset", offset);
            }
            else
            {
                // Keep the left part, fib2 long: step all three down by two.
                fib = fib2;
                fib1 -= fib2;
                fib2 = fib - fib1;
            }
            Show(t, fib, fib1, fib2);
            a.Range("search", offset + 1, Math.Min(offset + fib, n - 1));
        }

        // One element may be left, just after offset.
        if (fib1 == 1 && offset + 1 < n)
        {
            a.Pointer("probe", offset + 1);
            if (a.Get(offset + 1) == target)
            {
                a.Mark(offset + 1, "path");
                return offset + 1;
            }
        }
        a.Pointer("probe", -1);
        a.Range("search", 1, 0);
        t.Note("Nothing is left to search: the target is not in the array");
        return -1;
    }

    private static void Show(Tracer t, int fib, int fib1, int fib2)
    {
        t.Set("fib", fib);
        t.Set("fib1", fib1);
        t.Set("fib2", fib2);
    }

    public static void Run(JsonElement input, Tracer t) =>
        Search(t.Array("a", input.GetProperty("values")), t, input.GetProperty("target").GetInt32());
}
