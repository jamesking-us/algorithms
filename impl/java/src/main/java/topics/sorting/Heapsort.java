// Heapsort: build a max-heap in the array, then repeatedly move its largest value to the end.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class Heapsort {
    private Heapsort() {}

    public static void sort(TracedArray a, Tracer t) {
        int n = a.size();
        t.note("Build a max-heap: sift down every parent, from the last one back to the root");
        a.range("heap", 0, n - 1);
        for (int i = n / 2 - 1; i >= 0; i--) {
            siftDown(a, i, n);
        }
        t.note("Repeat: swap the largest value to the end of the heap, shrink the heap, repair it");
        for (int end = n - 1; end > 0; end--) {
            a.swap(0, end);
            a.mark(end, "done");
            a.range("heap", 0, end - 1);
            siftDown(a, 0, end);
        }
        a.range("heap", 0, -1);
        if (n > 0) {
            a.mark(0, "done");
        }
    }

    /** Let a[i] sink until neither child is larger. The heap is a[0..n-1]; i's children are 2i+1 and 2i+2. */
    private static void siftDown(TracedArray a, int i, int n) {
        while (2 * i + 1 < n) {
            int child = 2 * i + 1;
            if (child + 1 < n && a.less(child, child + 1)) {
                child++; // the larger of the two children
            }
            if (!a.less(i, child)) {
                break;
            }
            a.swap(i, child);
            i = child;
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values"), "heap"), t);
    }
}
