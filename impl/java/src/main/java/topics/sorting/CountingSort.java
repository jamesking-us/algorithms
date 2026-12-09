// Counting sort: sort small non-negative integers without comparing them.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class CountingSort {
    private CountingSort() {}

    /** Sort a, whose values must all be integers in 0..k. */
    public static void sort(TracedArray a, Tracer t, int k) {
        int n = a.size();
        TracedArray count = t.array("count", new int[k + 1]);
        TracedArray output = t.array("output", new int[n]);

        t.note("Count how many times each value occurs");
        for (int i = 0; i < n; i++) {
            int v = a.get(i);
            count.set(v, count.get(v) + 1);
        }

        t.note("Turn each count into the position where that value's block starts");
        int start = 0;
        for (int v = 0; v <= k; v++) {
            int occurrences = count.get(v);
            count.set(v, start);
            start += occurrences;
        }

        t.note("Place each value at the next free position of its block");
        for (int i = 0; i < n; i++) {
            int v = a.get(i);
            int position = count.get(v);
            output.set(position, v);
            output.mark(position, "done");
            count.set(v, position + 1);
        }

        t.note("Copy the sorted values back");
        for (int i = 0; i < n; i++) {
            a.set(i, output.get(i));
            a.mark(i, "done");
        }
    }

    public static void run(Json input, Tracer t) {
        int largest = 0;
        for (int value : input.get("values").asIntArray()) {
            largest = Math.max(largest, value);
        }
        sort(t.array("a", input.get("values")), t, largest);
    }
}
