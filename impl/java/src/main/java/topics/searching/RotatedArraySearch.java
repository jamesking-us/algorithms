// Search in a rotated sorted array: binary search, deciding at each step which half is still in sorted order.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class RotatedArraySearch {
    private RotatedArraySearch() {}

    /**
     * Return the index of target in a, or -1 if it is absent.
     *
     * <p>a is a rising array of distinct values that has been rotated: some prefix was moved to the end.
     */
    public static int search(TracedArray a, Tracer t, int target) {
        t.set("target", target);
        int lo = 0;
        int hi = a.size() - 1;
        a.range("search", lo, hi);
        while (lo <= hi) {
            int oldLo = lo;
            int oldHi = hi;
            int mid = lo + (hi - lo) / 2;
            a.pointer("mid", mid);
            int value = a.get(mid);
            if (value == target) {
                a.mark(mid, "path");
                a.range("sorted half", 0, -1);
                return mid;
            }
            int first = a.get(lo);
            if (first <= value) {
                // a[lo..mid] rises: the break, if any, is to the right of mid.
                a.range("sorted half", lo, mid);
                if (first <= target && target < value) {
                    t.note("a[" + lo + ".." + mid + "] is sorted and " + first + " <= " + target + " < " + value
                            + ": keep the left half");
                    hi = mid - 1;
                } else {
                    t.note("a[" + lo + ".." + mid + "] is sorted but " + target + " is not between " + first + " and "
                            + value + ": keep the right half");
                    lo = mid + 1;
                }
            } else {
                // The break is in a[lo..mid], so a[mid..hi] rises.
                int last = a.get(hi);
                a.range("sorted half", mid, hi);
                if (value < target && target <= last) {
                    t.note("a[" + mid + ".." + hi + "] is sorted and " + value + " < " + target + " <= " + last
                            + ": keep the right half");
                    lo = mid + 1;
                } else {
                    t.note("a[" + mid + ".." + hi + "] is sorted but " + target + " is not between " + value + " and "
                            + last + ": keep the left half");
                    hi = mid - 1;
                }
            }
            for (int i = oldLo; i <= oldHi; i++) {
                if (i < lo || i > hi) {
                    a.mark(i, "rejected");
                }
            }
            a.range("search", lo, hi);
        }
        a.pointer("mid", -1);
        a.range("sorted half", 0, -1);
        t.note("The search range is empty: the target is not in the array");
        return -1;
    }

    public static void run(Json input, Tracer t) {
        search(t.array("a", input.get("values")), t, input.get("target").asInt());
    }
}
