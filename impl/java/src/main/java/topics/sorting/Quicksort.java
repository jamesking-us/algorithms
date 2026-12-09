// Quicksort with Lomuto partitioning (last element as pivot).
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class Quicksort {
    private Quicksort() {}

    public static void sort(TracedArray a, Tracer t) {
        sort(a, t, 0, a.size() - 1);
    }

    private static void sort(TracedArray a, Tracer t, int lo, int hi) {
        t.enter("sort", "lo", lo, "hi", hi);
        a.range("subarray", lo, hi);
        if (lo < hi) {
            int p = partition(a, lo, hi);
            sort(a, t, lo, p - 1);
            sort(a, t, p + 1, hi);
        } else if (lo == hi) {
            a.mark(lo, "done");
        }
        t.exit();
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
        sort(t.array("a", input.get("values")), t);
    }
}
