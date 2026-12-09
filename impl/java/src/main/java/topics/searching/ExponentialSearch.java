// Exponential search: double a bound until it reaches the target, then binary search.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class ExponentialSearch {
    private ExponentialSearch() {}

    /** Return an index of target in the sorted array a, or -1 if it is absent. */
    public static int search(TracedArray a, Tracer t, int target) {
        t.set("target", target);
        int n = a.size();
        int bound = 1;
        a.pointer("bound", bound);
        while (bound < n && a.get(bound) < target) {
            bound *= 2;
            a.pointer("bound", bound);
        }
        a.pointer("bound", -1);
        return binarySearch(a, t, target, bound / 2, Math.min(bound, n - 1));
    }

    /** Return an index of target within a[lo .. hi], or -1 if it is absent. */
    private static int binarySearch(TracedArray a, Tracer t, int target, int lo, int hi) {
        a.range("search", lo, hi);
        a.pointer("lo", lo);
        a.pointer("hi", hi);
        while (lo <= hi) {
            int mid = lo + (hi - lo) / 2;
            a.pointer("mid", mid);
            int value = a.get(mid);
            if (value == target) {
                a.mark(mid, "path");
                return mid;
            }
            if (value < target) {
                lo = mid + 1;
                a.pointer("lo", lo);
            } else {
                hi = mid - 1;
                a.pointer("hi", hi);
            }
            a.range("search", lo, hi);
        }
        a.pointer("mid", -1);
        t.note("The search range is empty: the target is not in the array");
        return -1;
    }

    public static void run(Json input, Tracer t) {
        search(t.array("a", input.get("values")), t, input.get("target").asInt());
    }
}
