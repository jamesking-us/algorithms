// Flashsort: guess each value's class from where it lies between the minimum and maximum, move every value
// into its class's block by following cycles, then finish with insertion sort.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Flashsort {
    private Flashsort() {}

    /**
     * Sort a into rising order with m = classes.cols() classes. Row 0 of `classes` counts the values in
     * each class; row 1 then holds the end of each class's block, which moves down as the block fills.
     */
    public static void sort(TracedArray a, TracedGrid classes, Tracer t) {
        int n = a.size();
        int m = classes.cols();
        if (n < 2) {
            return;
        }
        // 1. Find the smallest and the largest value.
        int loAt = 0;
        int hiAt = 0;
        a.pointer("min", 0);
        a.pointer("max", 0);
        for (int i = 1; i < n; i++) {
            if (a.less(i, loAt)) {
                loAt = i;
                a.pointer("min", i);
            }
            if (a.less(hiAt, i)) {
                hiAt = i;
                a.pointer("max", i);
            }
        }
        int low = a.get(loAt);
        int high = a.get(hiAt);
        a.pointer("min", -1);
        a.pointer("max", -1);
        if (low == high) {
            t.note("Every value is the same: nothing to do");
            return;
        }

        // 2. Count the values in each class.
        t.note("Class of v = " + (m - 1) + " * (v - " + low + ") / (" + high + " - " + low + "), rounded down");
        for (int c = 0; c < m; c++) {
            classes.set(0, c, 0);
        }
        for (int i = 0; i < n; i++) {
            int value = a.get(i);
            int c = klass(value, m, low, high);
            int count = classes.get(0, c);
            classes.set(0, c, count + 1);
        }
        // 3. Prefix sums: the block for class k ends just before position end[k].
        t.note("Add up the counts: each class's block ends where the next one begins");
        int total = 0;
        for (int c = 0; c < m; c++) {
            int count = classes.get(0, c);
            total += count;
            classes.set(1, c, total);
        }
        // 4. Permute in cycles. Take a value, drop it at the top of its class's block, pick up what was there,
        //    and carry on until the cycle comes back to where it started.
        t.note("Move each value into its class's block, carrying the value it displaces onwards");
        a.swap(0, hiAt); // the maximum goes first, so the first cycle starts from a value of class m - 1
        int moves = 0;
        int start = 0;
        int k = m - 1;
        while (moves < n - 1) {
            // A position at or past the end of its value's block has been filled already: move on to one that is not.
            while (start > classes.value(1, k) - 1) {
                start++;
                k = klass(a.get(start), m, low, high);
            }
            a.pointer("cycle", start);
            int flash = a.get(start);
            while (start != classes.value(1, k)) {
                t.set("carrying", flash);
                k = klass(flash, m, low, high);
                int slot = classes.get(1, k) - 1;
                classes.set(1, k, slot);
                a.pointer("slot", slot);
                int held = a.get(slot);
                a.set(slot, flash);
                flash = held;
                moves++;
            }
            t.set("carrying", null); // the cycle closed: the value left in hand was the one it started from
            a.pointer("slot", -1);
        }
        a.pointer("cycle", -1);
        // 5. Each value is now in its class's block; insertion sort puts each block in order.
        t.note("Every value is in its class's block: insertion sort finishes the job");
        for (int i = 1; i < n; i++) {
            a.range("insertion sort", 0, i);
            int j = i;
            while (j > 0 && a.less(j, j - 1)) {
                a.swap(j - 1, j);
                j--;
            }
        }
        a.range("insertion sort", 0, -1);
        for (int i = 0; i < n; i++) {
            a.mark(i, "done");
        }
    }

    /** Linear interpolation: the minimum is in class 0, the maximum in class m - 1. */
    private static int klass(int value, int m, int low, int high) {
        return (m - 1) * (value - low) / (high - low);
    }

    public static void run(Json input, Tracer t) {
        int m = input.get("classes").asInt();
        TracedArray a = t.array("a", input.get("values"));
        List<String> cols = new ArrayList<>();
        for (int k = 0; k < m; k++) {
            cols.add(Integer.toString(k));
        }
        sort(a, t.table("classes", List.of("count", "end"), cols), t);
    }
}
