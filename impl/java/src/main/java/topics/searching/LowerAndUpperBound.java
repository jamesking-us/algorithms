// Lower and upper bound: where a run of equal values starts and ends in a sorted array.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class LowerAndUpperBound {
    private LowerAndUpperBound() {}

    /** Return the first index whose value is not less than target (a.size() if none). */
    public static int lowerBound(TracedArray a, int target) {
        int lo = 0;
        int hi = a.size();
        a.range("search", lo, hi - 1);
        a.pointer("lo", lo);
        a.pointer("hi", hi);
        while (lo < hi) {
            int mid = lo + (hi - lo) / 2;
            a.pointer("mid", mid);
            if (a.get(mid) < target) {
                lo = mid + 1;
                a.pointer("lo", lo);
            } else {
                hi = mid;
                a.pointer("hi", hi);
            }
            a.range("search", lo, hi - 1);
        }
        a.pointer("mid", -1);
        return lo;
    }

    /** Return the first index whose value is greater than target (a.size() if none). */
    public static int upperBound(TracedArray a, int target) {
        int lo = 0;
        int hi = a.size();
        a.range("search", lo, hi - 1);
        a.pointer("lo", lo);
        a.pointer("hi", hi);
        while (lo < hi) {
            int mid = lo + (hi - lo) / 2;
            a.pointer("mid", mid);
            if (a.get(mid) <= target) {
                lo = mid + 1;
                a.pointer("lo", lo);
            } else {
                hi = mid;
                a.pointer("hi", hi);
            }
            a.range("search", lo, hi - 1);
        }
        a.pointer("mid", -1);
        return lo;
    }

    /** Return {lower, upper}: the values equal to target are exactly a[lower .. upper-1]. */
    public static int[] equalRange(TracedArray a, Tracer t, int target) {
        t.set("target", target);
        t.note("Lower bound: find the first value that is not less than the target");
        int lower = lowerBound(a, target);
        a.pointer("lower", lower);
        t.note("Upper bound: find the first value that is greater than the target");
        int upper = upperBound(a, target);
        a.pointer("upper", upper);
        a.pointer("lo", -1);
        a.pointer("hi", -1);
        t.set("count", upper - lower);
        for (int i = lower; i < upper; i++) {
            a.mark(i, "path");
        }
        if (lower == upper) {
            t.note("The target is absent: both bounds are the position where it would be inserted");
        }
        return new int[] {lower, upper};
    }

    public static void run(Json input, Tracer t) {
        equalRange(t.array("a", input.get("values")), t, input.get("target").asInt());
    }
}
