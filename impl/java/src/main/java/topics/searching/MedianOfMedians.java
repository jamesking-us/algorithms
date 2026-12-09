// Median of medians: selection in linear time in the worst case, by choosing a pivot that cannot be bad.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class MedianOfMedians {
    private MedianOfMedians() {}

    /** The positions a partition leaves equal to the pivot: lt to gt, smaller values before, larger after. */
    private record PivotBlock(int lt, int gt) {}

    /**
     * Return the k-th smallest value, counting from k = 0 for the minimum.
     * Rearranges a so that the answer is at index k. Requires 0 &lt;= k &lt; a.size().
     */
    public static int find(TracedArray a, Tracer t, int k) {
        t.set("k", k);
        a.pointer("k", k);
        select(a, t, 0, a.size() - 1, k);
        a.range("search", k, k);
        int answer = a.get(k);
        a.mark(k, "path");
        return answer;
    }

    /** Rearrange a[lo..hi] so that a[k] holds the value that sorting the range would put there. */
    private static void select(TracedArray a, Tracer t, int lo, int hi, int k) {
        t.enter("select", "lo", lo, "hi", hi, "k", k);
        a.range("search", lo, hi);
        if (hi - lo < 5) {
            insertionSort(a, lo, hi);
        } else {
            int pivot = medianOfGroupMedians(a, t, lo, hi);
            a.range("search", lo, hi);
            PivotBlock block = partition(a, lo, hi, pivot);
            int lt = block.lt();
            int gt = block.gt();
            t.note("Pivot " + a.peek(lt) + ": " + (lt - lo) + " of the " + (hi - lo + 1) + " values are smaller and "
                    + (hi - gt) + " are larger");
            if (k < lt) {
                select(a, t, lo, lt - 1, k);
            } else if (k > gt) {
                select(a, t, gt + 1, hi, k);
            }
        }
        t.exit();
    }

    /** Find a pivot for a[lo..hi] that is certain to be near the middle; return its index. */
    private static int medianOfGroupMedians(TracedArray a, Tracer t, int lo, int hi) {
        // Sort each group of five (the last may be shorter): its median is then its middle value.
        for (int start = lo; start <= hi; start += 5) {
            int end = Math.min(start + 4, hi);
            a.range("group", start, end);
            insertionSort(a, start, end);
            a.mark((start + end) / 2, "active");
        }
        a.range("group", 0, -1);
        // Gather the medians at the front of the range.
        int count = 0;
        for (int start = lo; start <= hi; start += 5) {
            int median = (start + Math.min(start + 4, hi)) / 2;
            a.mark(median, "idle");
            a.swap(lo + count, median);
            count++;
        }
        a.range("row of medians", lo, lo + count - 1);
        // Their median is found by this same algorithm, on a fifth as many values.
        int middle = lo + (count - 1) / 2;
        select(a, t, lo, lo + count - 1, middle);
        if (count > 5) { // that call partitioned: its marks are true of the medians, not of this range
            for (int i = lo; i < lo + count; i++) {
                a.mark(i, "idle");
            }
        }
        a.range("row of medians", 0, -1);
        return middle;
    }

    /**
     * Split a[lo..hi] three ways around the value at index pivot: afterwards a[lo..lt-1] is smaller than the pivot,
     * a[lt..gt] equals it, and a[gt+1..hi] is larger.
     */
    private static PivotBlock partition(TracedArray a, int lo, int hi, int pivot) {
        a.swap(pivot, hi); // park the pivot at the end while the others are split
        a.mark(hi, "pivot");
        // Throughout the loop:
        //   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi-1] > pivot.
        int lt = lo;
        int i = lo;
        int gt = hi - 1;
        while (i <= gt) {
            if (a.less(i, hi)) {
                a.swap(lt, i);
                lt++;
                i++;
            } else if (a.less(hi, i)) {
                a.swap(i, gt);
                gt--;
            } else {
                i++;
            }
        }
        gt++;
        a.swap(gt, hi); // the pivot joins the values equal to it
        a.mark(hi, "idle");
        for (int j = lt; j <= gt; j++) {
            a.mark(j, "done");
        }
        return new PivotBlock(lt, gt);
    }

    /** Sort a[lo..hi], at most five values. */
    private static void insertionSort(TracedArray a, int lo, int hi) {
        for (int i = lo + 1; i <= hi; i++) {
            for (int j = i; j > lo && a.less(j, j - 1); j--) {
                a.swap(j - 1, j);
            }
        }
    }

    public static void run(Json input, Tracer t) {
        find(t.array("a", input.get("values")), t, input.get("k").asInt());
    }
}
