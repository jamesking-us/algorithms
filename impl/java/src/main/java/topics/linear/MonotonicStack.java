// Monotonic stack: a stack whose values stay in order from bottom to top. One pass with it finds,
// for every position, the next greater value to its right, or the largest rectangle under a histogram.
package topics.linear;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.Arrays;

public final class MonotonicStack {
    private MonotonicStack() {}

    /**
     * Write into {@code answer} the first value to the right of each position that is greater than it,
     * or -1 if there is none.
     *
     * <p>The stack holds the positions still waiting for their answer. Their values never increase from
     * the bottom to the top, so a new value that beats the top has found the answer for it, and may
     * go on to beat the positions below it too.
     */
    public static void nextGreater(TracedArray values, TracedArray answer, TracedStack stack) {
        for (int i = 0; i < values.size(); i++) {
            values.pointer("i", i);
            while (!stack.isEmpty() && values.less(stack.top(), i)) {
                int j = stack.pop();
                int value = values.get(i);
                answer.set(j, value);
                values.mark(j, "done");
            }
            stack.push(i);
            values.mark(i, "frontier");
        }
        values.pointer("i", -1);
        // Whatever is left on the stack has nothing greater to its right: its answer stays -1.
        while (!stack.isEmpty()) {
            int j = stack.pop();
            values.mark(j, "rejected");
        }
    }

    /**
     * The largest area of a rectangle that fits under the bars of a histogram, each one unit wide.
     *
     * <p>The stack holds positions whose heights never decrease from the bottom to the top. When a
     * lower bar arrives at i, each taller bar popped is the shortest bar of a rectangle that spans
     * from just after the bar below it on the stack to just before i: that is as far as it reaches.
     */
    public static int largestRectangle(TracedArray heights, TracedStack stack, Tracer t) {
        int n = heights.size();
        int best = 0;
        int bestLo = 0;
        int bestHi = -1;
        for (int i = 0; i <= n; i++) {
            heights.pointer("i", i < n ? i : -1);
            // Past the last bar comes an imaginary bar of height 0, lower than all of them.
            while (!stack.isEmpty() && (i == n || heights.less(i, stack.top()))) {
                int top = stack.pop();
                int height = heights.get(top);
                int left = stack.isEmpty() ? 0 : stack.top() + 1;
                int area = height * (i - left);
                heights.mark(top, "done");
                heights.range("rectangle", left, i - 1);
                t.set("area", height + " x " + (i - left) + " = " + area);
                if (area > best) {
                    best = area;
                    bestLo = left;
                    bestHi = i - 1;
                    t.set("best", best);
                }
            }
            if (i < n) {
                stack.push(i);
                heights.mark(i, "frontier");
            }
        }
        heights.range("rectangle", bestLo, bestHi);
        t.set("area", null);
        return best;
    }

    public static void run(Json input, Tracer t) {
        int[] values = input.get("values").asIntArray();
        if (input.get("problem").asString().equals("histogram")) {
            t.legend("frontier", "On the stack");
            t.legend("done", "Measured");
            TracedArray heights = t.array("heights", values);
            TracedStack stack = t.stack("stack");
            t.set("best", 0);
            int best = largestRectangle(heights, stack, t);
            t.note("The largest rectangle has area " + best);
        } else {
            t.legend("frontier", "Waiting");
            t.legend("done", "Answered");
            t.legend("rejected", "Nothing greater");
            TracedArray array = t.array("values", values);
            int[] none = new int[values.length];
            Arrays.fill(none, -1);
            TracedArray answer = t.array("next greater", none);
            TracedStack stack = t.stack("stack");
            nextGreater(array, answer, stack);
        }
    }
}
