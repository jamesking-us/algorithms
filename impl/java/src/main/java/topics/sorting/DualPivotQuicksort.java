// Dual-pivot quicksort (Yaroslavskiy): two pivots split each range into three parts.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class DualPivotQuicksort {
    private DualPivotQuicksort() {}

    public static void sort(TracedArray a, Tracer t) {
        sort(a, t, 0, a.size() - 1);
        a.range("subarray", 0, -1);
    }

    private static void sort(TracedArray a, Tracer t, int lo, int hi) {
        t.enter("sort", "lo", lo, "hi", hi);
        a.range("subarray", lo, hi);
        if (lo < hi) {
            // The pivots are p = a[lo] and q = a[hi], with p <= q. Throughout the loop:
            //   a[lo+1..lt-1] < p,  p <= a[lt..k-1] <= q,  a[k..gt] not examined yet,  a[gt+1..hi-1] > q.
            if (a.less(hi, lo)) {
                a.swap(lo, hi);
            }
            a.mark(lo, "pivot");
            a.mark(hi, "pivot");
            int lt = lo + 1;
            int k = lo + 1;
            int gt = hi - 1;
            a.pointer("lt", lt);
            a.pointer("gt", gt);
            while (k <= gt) {
                a.pointer("k", k);
                if (a.less(k, lo)) { // smaller than p: swap it to the left part
                    a.swap(k, lt);
                    lt++;
                    a.pointer("lt", lt);
                } else if (a.less(hi, k)) { // larger than q: find a value from the right end that is not
                    while (k < gt && a.less(hi, gt)) {
                        gt--;
                        a.pointer("gt", gt);
                    }
                    a.swap(k, gt);
                    gt--;
                    a.pointer("gt", gt);
                    if (a.less(k, lo)) { // the value that came back may belong on the left
                        a.swap(k, lt);
                        lt++;
                        a.pointer("lt", lt);
                    }
                }
                k++;
            }
            a.pointer("k", -1);
            a.pointer("lt", -1);
            a.pointer("gt", -1);
            lt--;
            gt++;
            a.swap(lo, lt); // the pivots move between the parts, to their final places
            a.swap(hi, gt);
            a.mark(lo, "idle");
            a.mark(hi, "idle");
            a.mark(lt, "done");
            a.mark(gt, "done");
            sort(a, t, lo, lt - 1);
            sort(a, t, lt + 1, gt - 1);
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
