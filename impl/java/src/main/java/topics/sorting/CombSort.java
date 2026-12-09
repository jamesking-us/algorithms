// Comb sort: bubble sort over values a gap apart, the gap shrinking by a factor of 1.3 until it is 1.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class CombSort {
    private CombSort() {}

    public static void sort(TracedArray a, Tracer t) {
        int n = a.size();
        int gap = n;
        boolean done = false;
        while (!done) {
            gap = gap * 10 / 13; // divide by 1.3, in integers so that every language agrees
            if (gap <= 1) {
                gap = 1;
                done = true; // with gap 1 this is bubble sort: a pass without a swap ends it
            }
            t.set("gap", gap);
            for (int i = 0; i < n - gap; i++) {
                if (a.less(i + gap, i)) {
                    a.swap(i, i + gap);
                    done = false;
                }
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
