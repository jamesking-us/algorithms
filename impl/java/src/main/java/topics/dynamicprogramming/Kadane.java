// Kadane's algorithm: the contiguous run of values with the largest sum, in one pass.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class Kadane {
    private Kadane() {}

    /** a[lo..hi] sums to total. */
    public record Window(int lo, int hi, int total) {}

    /** Return the window with the largest sum of any non-empty run in a. */
    public static Window maxSubarray(TracedArray a, Tracer t) {
        a.pointer("i", 0);
        int current = a.get(0); // the largest sum of a run that ends exactly at i
        int start = 0; // where that run begins
        a.pointer("start", start);
        t.set("current sum", current);
        int best = current;
        int lo = 0;
        int hi = 0;
        a.range("best window", lo, hi);
        t.set("best sum", best);

        for (int i = 1; i < a.size(); i++) {
            a.pointer("i", i);
            int x = a.get(i);
            if (current < 0) {
                current = x; // a run that sums to less than nothing is not worth extending
                start = i;
                a.pointer("start", start);
            } else {
                current += x;
            }
            t.set("current sum", current);
            if (current > best) {
                best = current;
                lo = start;
                hi = i;
                a.range("best window", lo, hi);
                t.set("best sum", best);
            }
        }
        return new Window(lo, hi, best);
    }

    public static void run(Json input, Tracer t) {
        maxSubarray(t.array("a", input.get("values")), t);
    }
}
