// Monotonic stack: a stack whose values stay in order from bottom to top. One pass with it finds,
// for every position, the next greater value to its right, or the largest rectangle under a histogram.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

public static class MonotonicStack
{
    /// <summary>
    /// Write into <paramref name="answer"/> the first value to the right of each position that is
    /// greater than it, or -1 if there is none.
    /// The stack holds the positions still waiting for their answer. Their values never increase from
    /// the bottom to the top, so a new value that beats the top has found the answer for it, and may
    /// go on to beat the positions below it too.
    /// </summary>
    public static void NextGreater(TracedArray values, TracedArray answer, TracedStack stack)
    {
        for (int i = 0; i < values.Length; i++)
        {
            values.Pointer("i", i);
            while (!stack.IsEmpty && values.Less(stack.Top, i))
            {
                int j = stack.Pop();
                int value = values.Get(i);
                answer.Set(j, value);
                values.Mark(j, "done");
            }
            stack.Push(i);
            values.Mark(i, "frontier");
        }
        values.Pointer("i", -1);
        // Whatever is left on the stack has nothing greater to its right: its answer stays -1.
        while (!stack.IsEmpty)
        {
            int j = stack.Pop();
            values.Mark(j, "rejected");
        }
    }

    /// <summary>
    /// The largest area of a rectangle that fits under the bars of a histogram, each one unit wide.
    /// The stack holds positions whose heights never decrease from the bottom to the top. When a
    /// lower bar arrives at i, each taller bar popped is the shortest bar of a rectangle that spans
    /// from just after the bar below it on the stack to just before i: that is as far as it reaches.
    /// </summary>
    public static int LargestRectangle(TracedArray heights, TracedStack stack, Tracer t)
    {
        int n = heights.Length;
        int best = 0;
        int bestLo = 0;
        int bestHi = -1;
        for (int i = 0; i <= n; i++)
        {
            heights.Pointer("i", i < n ? i : -1);
            // Past the last bar comes an imaginary bar of height 0, lower than all of them.
            while (!stack.IsEmpty && (i == n || heights.Less(i, stack.Top)))
            {
                int top = stack.Pop();
                int height = heights.Get(top);
                int left = stack.IsEmpty ? 0 : stack.Top + 1;
                int area = height * (i - left);
                heights.Mark(top, "done");
                heights.Range("rectangle", left, i - 1);
                t.Set("area", $"{height} x {i - left} = {area}");
                if (area > best)
                {
                    best = area;
                    (bestLo, bestHi) = (left, i - 1);
                    t.Set("best", best);
                }
            }
            if (i < n)
            {
                stack.Push(i);
                heights.Mark(i, "frontier");
            }
        }
        heights.Range("rectangle", bestLo, bestHi);
        t.Set("area", null);
        return best;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = [.. input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32())];
        if (input.GetProperty("problem").GetString() == "histogram")
        {
            t.Legend("frontier", "On the stack");
            t.Legend("done", "Measured");
            TracedArray heights = t.Array("heights", values);
            TracedStack stack = t.Stack("stack");
            t.Set("best", 0);
            int best = LargestRectangle(heights, stack, t);
            t.Note($"The largest rectangle has area {best}");
        }
        else
        {
            t.Legend("frontier", "Waiting");
            t.Legend("done", "Answered");
            t.Legend("rejected", "Nothing greater");
            TracedArray array = t.Array("values", values);
            TracedArray answer = t.Array("next greater", Enumerable.Repeat(-1, values.Length));
            TracedStack stack = t.Stack("stack");
            NextGreater(array, answer, stack);
        }
    }
}
