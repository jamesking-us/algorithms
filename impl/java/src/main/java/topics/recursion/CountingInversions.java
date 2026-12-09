// Counting inversions: merge sort that also counts the pairs it finds out of order.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

/** Sorts an array by merge sort, adding up the inversions each merge uncovers. */
public final class CountingInversions {
    private final TracedArray a;
    private final TracedArray aux; // scratch space: each merge overwrites the part it uses
    private final Tracer t;
    private long total; // inversions found so far

    private CountingInversions(TracedArray a, Tracer t) {
        this.a = a;
        this.aux = t.array("aux", a.toArray());
        this.t = t;
    }

    /** Sort a[lo..hi], counting the inversions inside it. */
    private void sort(int lo, int hi) {
        t.enter("sort", "lo", lo, "hi", hi);
        if (lo < hi) {
            int mid = (lo + hi) / 2;
            sort(lo, mid);
            sort(mid + 1, hi);
            merge(lo, mid, hi);
        }
        t.exit();
    }

    /** Merge the sorted runs a[lo..mid] and a[mid+1..hi], counting the pairs split between them that are out of order. */
    private void merge(int lo, int mid, int hi) {
        a.range("subarray", lo, hi);
        aux.range("left run", lo, mid);
        aux.range("right run", mid + 1, hi);
        for (int k = lo; k <= hi; k++) {
            aux.set(k, a.get(k));
        }
        int i = lo;
        int j = mid + 1;
        long before = total;
        for (int k = lo; k <= hi; k++) {
            if (i > mid || (j <= hi && aux.less(j, i))) {
                if (i <= mid) {
                    // The right value is smaller than every value still waiting in the left run.
                    // It stood behind each of them, so each one makes an inversion with it.
                    aux.range("greater and before it", i, mid);
                    total += mid - i + 1;
                    t.set("inversions", total);
                }
                a.set(k, aux.get(j));
                j++;
            } else {
                a.set(k, aux.get(i));
                i++;
            }
        }
        if (total > before) {
            aux.range("greater and before it", 0, -1);
        }
    }

    /** Sort a and return the number of pairs i &lt; j with a[i] &gt; a[j] it had before. */
    public static long count(TracedArray a, Tracer t) {
        CountingInversions counter = new CountingInversions(a, t);
        t.set("inversions", 0);
        counter.sort(0, a.size() - 1);
        a.range("subarray", 0, -1);
        counter.aux.range("left run", 0, -1);
        counter.aux.range("right run", 0, -1);
        return counter.total;
    }

    public static void run(Json input, Tracer t) {
        count(t.array("values", input.get("values")), t);
    }
}
