// Insertion sort: grow a sorted prefix by sinking each new value into place.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class InsertionSort {
    private InsertionSort() {}

    public static void sort(TracedArray a) {
        int n = a.size();
        for (int i = 1; i < n; i++) {
            a.range("prefix", 0, i); // a[0..i-1] is sorted; a[i] joins it
            for (int j = i; j > 0 && a.less(j, j - 1); j--) {
                a.swap(j - 1, j);
            }
        }
        a.range("prefix", 0, -1);
        for (int i = 0; i < n; i++) {
            a.mark(i, "done");
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")));
    }
}
