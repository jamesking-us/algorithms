// Quickselect: the value that sorting would put at index k, without sorting everything.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class Quickselect {
    private Quickselect() {}

    /**
     * Return the k-th smallest value, counting from k = 0 for the minimum.
     * Rearranges a so that the answer is at index k. Requires 0 &lt;= k &lt; a.size().
     */
    public static int select(TracedArray a, Tracer t, int k) {
        t.set("k", k);
        a.pointer("k", k);
        int lo = 0;
        int hi = a.size() - 1;
        while (lo < hi) {
            a.range("search", lo, hi);
            int p = partition(a, lo, hi);
            if (p == k) {
                break;
            }
            if (k < p) {
                hi = p - 1;
            } else {
                lo = p + 1;
            }
        }
        a.range("search", k, k);
        int answer = a.get(k);
        a.mark(k, "path");
        return answer;
    }

    /** Move everything smaller than the pivot to its left; return the pivot's index. */
    private static int partition(TracedArray a, int lo, int hi) {
        a.mark(hi, "pivot");
        int i = lo;
        for (int j = lo; j < hi; j++) {
            if (a.less(j, hi)) {
                a.swap(i, j);
                i++;
            }
        }
        a.swap(i, hi);
        a.mark(i, "done");
        return i;
    }

    public static void run(Json input, Tracer t) {
        select(t.array("a", input.get("values")), t, input.get("k").asInt());
    }
}
