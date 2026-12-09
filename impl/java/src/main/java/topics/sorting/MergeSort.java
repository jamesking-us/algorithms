// Top-down merge sort with one auxiliary array.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class MergeSort {
    private MergeSort() {}

    public static void sort(TracedArray a, Tracer t) {
        TracedArray aux = t.array("aux", a.toArray()); // scratch space: each merge overwrites the part it uses
        sort(a, aux, t, 0, a.size() - 1);
        a.range("subarray", 0, -1);
        aux.range("left run", 0, -1);
        aux.range("right run", 0, -1);
        if (a.size() == 1) {
            a.mark(0, "done");
        }
    }

    private static void sort(TracedArray a, TracedArray aux, Tracer t, int lo, int hi) {
        t.enter("sort", "lo", lo, "hi", hi);
        if (lo < hi) {
            int mid = lo + (hi - lo) / 2;
            sort(a, aux, t, lo, mid);
            sort(a, aux, t, mid + 1, hi);
            merge(a, aux, lo, mid, hi);
        }
        t.exit();
    }

    /** Merge the sorted runs a[lo..mid] and a[mid+1..hi] into one sorted run. */
    private static void merge(TracedArray a, TracedArray aux, int lo, int mid, int hi) {
        boolean last = lo == 0 && hi == a.size() - 1; // the last merge puts every value in its final position
        a.range("subarray", lo, hi);
        aux.range("left run", lo, mid);
        aux.range("right run", mid + 1, hi);
        for (int k = lo; k <= hi; k++) {
            aux.set(k, a.get(k));
        }
        int i = lo;
        int j = mid + 1;
        for (int k = lo; k <= hi; k++) {
            // Take from the right run only if its value is strictly smaller, so equal values keep their order.
            if (i > mid || (j <= hi && aux.less(j, i))) {
                a.set(k, aux.get(j));
                j++;
            } else {
                a.set(k, aux.get(i));
                i++;
            }
            if (last) {
                a.mark(k, "done");
            }
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t);
    }
}
