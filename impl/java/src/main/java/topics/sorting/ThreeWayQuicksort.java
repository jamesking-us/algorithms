// Quicksort with three-way partitioning (first element as pivot).
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class ThreeWayQuicksort {
    private ThreeWayQuicksort() {}

    public static void sort(TracedArray a, Tracer t) {
        sort(a, t, 0, a.size() - 1);
        a.range("subarray", 0, -1);
    }

    private static void sort(TracedArray a, Tracer t, int lo, int hi) {
        t.enter("sort", "lo", lo, "hi", hi);
        a.range("subarray", lo, hi);
        if (lo < hi) {
            // The pivot is the value that starts at a[lo]. Throughout the loop:
            //   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi] > pivot.
            int lt = lo;
            int i = lo + 1;
            int gt = hi;
            a.range("pivot block", lt, i - 1);
            while (i <= gt) {
                if (a.less(i, lt)) { // smaller: swap it in front of the pivot block
                    a.swap(lt, i);
                    lt++;
                    i++;
                    a.range("pivot block", lt, i - 1);
                } else if (a.less(lt, i)) { // larger: swap it to the far end
                    a.swap(i, gt);
                    gt--;
                } else { // equal: the pivot block grows
                    i++;
                    a.range("pivot block", lt, i - 1);
                }
            }
            for (int k = lt; k <= gt; k++) {
                a.mark(k, "done");
            }
            a.range("pivot block", 0, -1);
            sort(a, t, lo, lt - 1);
            sort(a, t, gt + 1, hi);
        } else if (lo == hi) {
            a.mark(lo, "done");
        }
        t.exit();
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t);
    }
}
