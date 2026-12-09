// Odd-even transposition sort: phases that compare disjoint neighbouring pairs, alternately starting at 0 and at 1.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class OddEvenSort {
    private OddEvenSort() {}

    public static void sort(TracedArray a, Tracer t) {
        int n = a.size();
        int quiet = 0; // phases in a row without a swap: after two, every neighbouring pair is in order
        for (int phase = 0; phase < n; phase++) { // n phases always suffice
            int first = phase % 2; // pairs (0,1), (2,3), ... then (1,2), (3,4), ...
            t.set("phase", phase + 1);
            t.set("pairs", first == 0 ? "(0,1), (2,3), ..." : "(1,2), (3,4), ...");
            boolean swapped = false;
            // The pairs of one phase share no position, so they could all be compared at the same time.
            for (int i = first; i < n - 1; i += 2) {
                if (a.less(i + 1, i)) {
                    a.swap(i, i + 1);
                    swapped = true;
                }
            }
            quiet = swapped ? 0 : quiet + 1;
            if (quiet == 2) {
                break;
            }
        }
        for (int i = 0; i < n; i++) {
            a.mark(i, "done");
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t);
    }
}
