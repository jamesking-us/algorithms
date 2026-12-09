// Monotonic queue: a deque of positions whose values decrease from front to back. It gives the
// maximum of every window of k consecutive values in one pass, at a constant cost per value on average.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

public static class MonotonicQueue
{
    /// <summary>
    /// Write the maximum of values[s..s+k-1] into maximum[s] for every start s.
    /// The deque holds, in deque[front..back-1], positions inside the window whose values decrease
    /// from front to back. Each one is the maximum of some window still to come; a value that is beaten
    /// by a newer one to its right never can be, so it leaves from the back. The front is therefore the
    /// maximum of the current window, and it leaves once the window has slid past it.
    /// </summary>
    public static void SlidingMaximum(TracedArray values, int k, TracedArray deque, TracedArray maximum)
    {
        int front = 0; // deque[front] is the position of the current maximum
        int back = 0; // one past the last position in the deque
        for (int i = 0; i < values.Length; i++)
        {
            values.Range("window", Math.Max(0, i - k + 1), i);
            // The window lost position i - k: if that was the front, it goes.
            if (front < back)
            {
                int first = deque.Get(front);
                if (first <= i - k)
                {
                    values.Mark(first, "idle");
                    front++;
                    deque.Range("deque", front, back - 1);
                }
            }
            // Values not greater than the new one can never be a maximum again.
            while (front < back)
            {
                int last = deque.Get(back - 1);
                if (values.Less(i, last))
                {
                    break;
                }
                values.Mark(last, "rejected");
                back--;
                deque.Range("deque", front, back - 1);
            }
            deque.Set(back, i);
            back++;
            deque.Range("deque", front, back - 1);
            values.Mark(i, "frontier");
            if (i >= k - 1)
            {
                int first = deque.Get(front);
                int best = values.Get(first);
                maximum.Set(i - k + 1, best);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "In the deque");
        t.Legend("rejected", "Beaten");
        int k = input.GetProperty("k").GetInt32();
        int[] values = [.. input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32())];
        int n = values.Length;
        TracedArray array = t.Array("values", values);
        TracedArray deque = t.Array("deque", new int[n]); // each position enters once, so n slots are enough
        deque.Extent(0, n);
        int windows = Math.Max(0, n - k + 1);
        TracedArray maximum = t.Array("maximum", new int[windows]);
        maximum.Extent(0, windows);
        t.Set("k", k);
        SlidingMaximum(array, k, deque, maximum);
    }
}
