// Introsort: quicksort that counts how deep it has gone and hands a range to heapsort when that is too deep.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class Introsort {
    private Introsort() {}

    private static final int SMALL = 5; // a range shorter than this is finished by insertion sort; libraries use 16 to 32

    public static void sort(TracedArray a, Tracer t) {
        int n = a.size();
        int limit = 2 * floorLog2(n); // balanced quicksort needs about log2(n) levels; twice that means it is going badly
        t.set("depth limit", limit);
        sort(a, t, 0, n - 1, 0, limit);
        a.range("subarray", 0, -1);
    }

    private static void sort(TracedArray a, Tracer t, int lo, int hi, int depth, int limit) {
        t.enter("sort", "lo", lo, "hi", hi, "depth", depth);
        a.range("subarray", lo, hi);
        if (hi - lo + 1 < SMALL) {
            insertionSort(a, lo, hi);
        } else if (depth == limit) {
            t.note("Depth " + depth + " is the limit: quicksort stops here and heapsort finishes positions "
                    + lo + " to " + hi);
            heapsort(a, lo, hi);
        } else {
            int p = partition(a, lo, hi);
            sort(a, t, lo, p - 1, depth + 1, limit);
            sort(a, t, p + 1, hi, depth + 1, limit);
        }
        t.exit();
    }

    /** Partition a[lo..hi] around the median of its first, middle and last values; return the pivot's index. */
    private static int partition(TracedArray a, int lo, int hi) {
        int mid = lo + (hi - lo) / 2;
        // Put the three samples in order. Then a[lo] and a[hi] are already on the correct sides of the pivot, a[mid].
        if (a.less(mid, lo)) {
            a.swap(lo, mid);
        }
        if (a.less(hi, lo)) {
            a.swap(lo, hi);
        }
        if (a.less(hi, mid)) {
            a.swap(mid, hi);
        }
        a.swap(mid, hi - 1); // park the pivot beside the last value while the rest is partitioned
        a.mark(hi - 1, "pivot");
        int i = lo + 1;
        for (int j = lo + 1; j < hi - 1; j++) {
            if (a.less(j, hi - 1)) {
                a.swap(i, j);
                i++;
            }
        }
        a.mark(hi - 1, "idle");
        a.swap(i, hi - 1);
        a.mark(i, "done");
        return i;
    }

    /** Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it. */
    private static void insertionSort(TracedArray a, int lo, int hi) {
        for (int i = lo + 1; i <= hi; i++) {
            int j = i;
            while (j > lo && a.less(j, j - 1)) {
                a.swap(j - 1, j);
                j--;
            }
        }
        for (int i = lo; i <= hi; i++) {
            a.mark(i, "done");
        }
    }

    /** Sort a[lo..hi] in O(n log n) whatever its order: build a max-heap there, then move its largest to the end. */
    private static void heapsort(TracedArray a, int lo, int hi) {
        int n = hi - lo + 1;
        a.range("heap", lo, hi);
        for (int i = n / 2 - 1; i >= 0; i--) {
            siftDown(a, lo, i, n);
        }
        for (int end = n - 1; end > 0; end--) {
            a.swap(lo, lo + end);
            a.mark(lo + end, "done");
            a.range("heap", lo, lo + end - 1);
            siftDown(a, lo, 0, end);
        }
        a.range("heap", 0, -1);
        a.mark(lo, "done");
    }

    /** Let the heap's value i sink until neither child is larger. The heap is a[lo..lo+n-1], with its root at lo. */
    private static void siftDown(TracedArray a, int lo, int i, int n) {
        while (2 * i + 1 < n) {
            int child = 2 * i + 1;
            if (child + 1 < n && a.less(lo + child, lo + child + 1)) {
                child++; // the larger of the two children
            }
            if (!a.less(lo + i, lo + child)) {
                break;
            }
            a.swap(lo + i, lo + child);
            i = child;
        }
    }

    /** The largest k with 2^k &lt;= n, and 0 when n is 0. */
    private static int floorLog2(int n) {
        int k = 0;
        while (n > 1) {
            n /= 2;
            k++;
        }
        return k;
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t);
    }
}
