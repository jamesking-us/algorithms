// Maximum subarray by divide and conquer: the best run lies in the left half, the right half, or across the middle.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class MaximumSubarrayDivideAndConquer {
    private MaximumSubarrayDivideAndConquer() {}

    /** A run a[start..end] and its sum. */
    public record Run(int start, int end, int sum) {}

    /** Return the run of a with the largest sum of any non-empty run. */
    public static Run maxSubarray(TracedArray a, Tracer t) {
        Run best = bestIn(a, t, 0, a.size() - 1);
        a.range("subarray", 0, -1);
        a.range("crossing", 0, -1);
        a.range("best", best.start(), best.end());
        for (int i = best.start(); i <= best.end(); i++) {
            a.mark(i, "path");
        }
        t.set("best sum", best.sum());
        return best;
    }

    /** The run with the largest sum inside a[lo..hi]. */
    private static Run bestIn(TracedArray a, Tracer t, int lo, int hi) {
        t.enter("best", "lo", lo, "hi", hi);
        a.range("subarray", lo, hi);
        if (lo == hi) {
            Run single = new Run(lo, lo, a.get(lo)); // one value: the only run there is
            t.exit();
            return single;
        }
        int mid = (lo + hi) / 2;
        Run left = bestIn(a, t, lo, mid);
        Run right = bestIn(a, t, mid + 1, hi);
        a.range("subarray", lo, hi);
        Run crossing = bestCrossing(a, lo, mid, hi);
        t.set("left best", left.sum());
        t.set("crossing best", crossing.sum());
        t.set("right best", right.sum());
        Run answer = left; // on a tie, left beats crossing and crossing beats right
        if (crossing.sum() > answer.sum()) {
            answer = crossing;
        }
        if (right.sum() > answer.sum()) {
            answer = right;
        }
        a.range("crossing", 0, -1);
        t.exit();
        return answer;
    }

    /** The best run that contains both a[mid] and a[mid + 1]: the best end leftwards plus the best end rightwards. */
    private static Run bestCrossing(TracedArray a, int lo, int mid, int hi) {
        a.pointer("mid", mid);
        int total = 0;
        int leftSum = 0;
        int start = mid;
        for (int i = mid; i >= lo; i--) {
            total += a.get(i);
            if (i == mid || total > leftSum) { // the run must hold a[mid], so its first sum always counts
                leftSum = total;
                start = i;
                a.range("crossing", start, mid);
            }
        }
        total = 0;
        int rightSum = 0;
        int end = mid + 1;
        for (int j = mid + 1; j <= hi; j++) {
            total += a.get(j);
            if (j == mid + 1 || total > rightSum) {
                rightSum = total;
                end = j;
                a.range("crossing", start, end);
            }
        }
        a.pointer("mid", -1);
        return new Run(start, end, leftSum + rightSum);
    }

    public static void run(Json input, Tracer t) {
        maxSubarray(t.array("values", input.get("values")), t);
    }
}
