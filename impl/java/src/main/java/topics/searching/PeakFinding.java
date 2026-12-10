// Peak finding: binary search on the slope finds a value no smaller than its neighbours, in a row of values
// or, column by column, in a grid.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;

public final class PeakFinding {
    private PeakFinding() {}

    /** Return an index i with a[i] &gt;= a[i - 1] and a[i] &gt;= a[i + 1] (a missing neighbour counts as smaller). */
    public static int findPeak(TracedArray a, Tracer t) {
        int lo = 0;
        int hi = a.size() - 1;
        a.range("search", lo, hi);
        while (lo < hi) {
            int mid = lo + (hi - lo) / 2;
            a.pointer("mid", mid);
            if (a.less(mid, mid + 1)) {
                // Uphill to the right: walking right from mid must reach a peak before the end.
                t.note("a[" + mid + "] < a[" + (mid + 1) + "]: the slope rises, so a peak lies to the right");
                for (int i = lo; i <= mid; i++) {
                    a.mark(i, "rejected");
                }
                lo = mid + 1;
            } else {
                // Level or downhill: walking left from mid + 1 must reach a peak at or after lo.
                t.note("a[" + mid + "] >= a[" + (mid + 1) + "]: the slope falls, so a peak lies at " + mid
                        + " or to its left");
                for (int i = mid + 1; i <= hi; i++) {
                    a.mark(i, "rejected");
                }
                hi = mid;
            }
            a.range("search", lo, hi);
        }
        a.pointer("mid", -1);
        a.mark(lo, "path");
        return lo;
    }

    /** Return {r, c} whose value is no smaller than the four cells around it. */
    public static int[] findPeak2d(TracedGrid m, Tracer t) {
        int lo = 0;
        int hi = m.cols() - 1;
        while (true) {
            int mid = lo + (hi - lo) / 2;
            t.set("column", mid);
            // The largest value in the middle column is no smaller than anything above or below it.
            int best = 0;
            int top = m.get(0, mid);
            for (int r = 1; r < m.rows(); r++) {
                int value = m.get(r, mid);
                if (value > top) {
                    best = r;
                    top = value;
                }
            }
            m.mark(best, mid, "active");
            int left = mid > 0 ? m.get(best, mid - 1) : top;
            if (left > top) {
                t.note(left + " on the left beats the column's largest, " + top
                        + ": a peak lies in the columns to the left");
                for (int c = mid; c <= hi; c++) {
                    for (int r = 0; r < m.rows(); r++) {
                        m.mark(r, c, "rejected");
                    }
                }
                hi = mid - 1;
                continue;
            }
            int right = mid < m.cols() - 1 ? m.get(best, mid + 1) : top;
            if (right > top) {
                t.note(right + " on the right beats the column's largest, " + top
                        + ": a peak lies in the columns to the right");
                for (int c = lo; c <= mid; c++) {
                    for (int r = 0; r < m.rows(); r++) {
                        m.mark(r, c, "rejected");
                    }
                }
                lo = mid + 1;
                continue;
            }
            t.note(top + " is the largest in its column and no smaller than its left and right neighbours: a peak");
            m.mark(best, mid, "path");
            return new int[] {best, mid};
        }
    }

    public static void run(Json input, Tracer t) {
        if (input.has("values")) {
            findPeak(t.array("a", input.get("values")), t);
        } else {
            findPeak2d(t.grid("heights", input.get("heights")), t);
        }
    }
}
