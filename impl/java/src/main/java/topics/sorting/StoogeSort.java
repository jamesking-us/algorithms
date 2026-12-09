// Stooge sort: sort the first two thirds, then the last two thirds, then the first two thirds again.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class StoogeSort {
    private StoogeSort() {}

    public static void sort(TracedArray a, Tracer t) {
        if (a.size() > 0) {
            sort(a, t, 0, a.size() - 1);
        }
        a.range("part", 0, -1);
        for (int i = 0; i < a.size(); i++) {
            a.mark(i, "done");
        }
    }

    /** Sort a[lo..hi]. */
    private static void sort(TracedArray a, Tracer t, int lo, int hi) {
        t.enter("sort", "lo", lo, "hi", hi);
        a.range("part", lo, hi);
        if (a.less(hi, lo)) {
            a.swap(lo, hi);
        }
        if (hi - lo + 1 > 2) {
            int third = (hi - lo + 1) / 3;
            sort(a, t, lo, hi - third); // first two thirds
            sort(a, t, lo + third, hi); // last two thirds: the largest third is now in place
            sort(a, t, lo, hi - third); // first two thirds again
        }
        t.exit();
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t);
    }
}
