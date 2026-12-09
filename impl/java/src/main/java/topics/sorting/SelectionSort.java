// Selection sort: repeatedly move the smallest remaining value to the front.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class SelectionSort {
    private SelectionSort() {}

    public static void sort(TracedArray a) {
        int n = a.size();
        for (int i = 0; i < n - 1; i++) {
            int smallest = i;
            a.pointer("smallest", smallest);
            for (int j = i + 1; j < n; j++) {
                if (a.less(j, smallest)) {
                    smallest = j;
                    a.pointer("smallest", smallest);
                }
            }
            a.swap(i, smallest);
            a.mark(i, "done");
        }
        a.pointer("smallest", -1);
        if (n > 0) {
            a.mark(n - 1, "done"); // the one value left is the largest
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")));
    }
}
