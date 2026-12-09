// Bubble sort, stopping early when a pass makes no swap.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class BubbleSort {
    private BubbleSort() {}

    public static void sort(TracedArray a) {
        int end = a.size() - 1; // everything after `end` is in its final position
        boolean swapped = true;
        while (end > 0 && swapped) {
            swapped = false;
            for (int j = 0; j < end; j++) {
                if (a.less(j + 1, j)) {
                    a.swap(j, j + 1);
                    swapped = true;
                }
            }
            a.mark(end, "done");
            end--;
        }
        for (int i = end; i >= 0; i--) { // no swap in the last pass: the rest is in order too
            a.mark(i, "done");
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")));
    }
}
