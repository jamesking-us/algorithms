// Sliding window: the largest sum of k consecutive values, in one pass.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class SlidingWindow {
    private SlidingWindow() {}

    /** Return the largest sum of any k consecutive values. Requires 1 &lt;= k &lt;= a.size(). */
    public static int maxWindowSum(TracedArray a, Tracer t, int k) {
        t.set("k", k);
        a.range("window", 0, k - 1);
        int total = 0;
        for (int i = 0; i < k; i++) {
            total += a.get(i);
        }
        t.set("sum", total);
        int best = total;
        int bestStart = 0;
        t.set("best", best);
        a.pointer("best", bestStart);

        for (int right = k; right < a.size(); right++) {
            int left = right - k + 1;
            total += a.get(right);  // this value enters the window
            total -= a.get(left - 1);  // this value leaves it
            a.range("window", left, right);
            t.set("sum", total);
            if (total > best) {
                best = total;
                bestStart = left;
                t.set("best", best);
                a.pointer("best", bestStart);
            }
        }

        a.range("window", bestStart, bestStart + k - 1);
        for (int i = bestStart; i < bestStart + k; i++) {
            a.mark(i, "path");
        }
        return best;
    }

    public static void run(Json input, Tracer t) {
        maxWindowSum(t.array("a", input.get("values")), t, input.get("k").asInt());
    }
}
