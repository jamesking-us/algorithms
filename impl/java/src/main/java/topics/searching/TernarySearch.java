// Ternary search: find the peak of values that rise and then fall.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class TernarySearch {
    private TernarySearch() {}

    /**
     * Return the index of the maximum of a unimodal array.
     * The values must strictly increase up to the maximum and strictly decrease after it
     * (either side may be empty). Requires a.size() &gt;= 1.
     */
    public static int search(TracedArray a) {
        int lo = 0;
        int hi = a.size() - 1;
        a.range("search", lo, hi);
        while (lo < hi) {
            int third = (hi - lo) / 3;
            int m1 = lo + third;
            int m2 = hi - third;
            a.pointer("m1", m1);
            a.pointer("m2", m2);
            if (a.less(m1, m2)) {
                lo = m1 + 1;  // still rising at m1: the peak is to its right
            } else {
                hi = m2 - 1;  // already falling at m2: the peak is to its left
            }
            a.range("search", lo, hi);
        }
        a.pointer("m1", -1);
        a.pointer("m2", -1);
        a.mark(lo, "path");
        return lo;
    }

    public static void run(Json input, Tracer t) {
        search(t.array("a", input.get("values")));
    }
}
