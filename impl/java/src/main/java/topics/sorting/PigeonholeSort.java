// Pigeonhole sort: one hole for every value in the range, each value dropped into its own hole, then the holes emptied in order.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedBuckets;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PigeonholeSort {
    private PigeonholeSort() {}

    public static void sort(TracedArray a, Tracer t) {
        int n = a.size();
        if (n == 0) {
            return;
        }
        t.note("Find the smallest and largest values: the range decides how many holes there are");
        int smallest = a.get(0);
        int largest = smallest;
        for (int i = 1; i < n; i++) {
            int v = a.get(i);
            smallest = Math.min(smallest, v);
            largest = Math.max(largest, v);
        }
        t.set("min", smallest);
        t.set("max", largest);
        // Hole h is for the value smallest + h, and is headed by that value.
        List<String> values = new ArrayList<>();
        for (int h = 0; h <= largest - smallest; h++) {
            values.add(Integer.toString(smallest + h));
        }
        TracedBuckets holes = t.buckets("holes", largest - smallest + 1, values);

        t.note("Drop each value into its hole");
        for (int i = 0; i < n; i++) {
            int v = a.get(i);
            int h = v - smallest;
            t.set("hole", h);
            holes.put(h, v);
        }
        t.set("hole", null);

        t.note("Visit the holes in order and take the values out, first in first out");
        int k = 0;
        for (int h = 0; h < holes.count(); h++) {
            holes.probe(h);
            while (holes.size(h) > 0) {
                int v = holes.peekKey(h, 0);
                holes.remove(h, 0);
                a.set(k, v);
                a.mark(k, "done");
                k++;
            }
        }
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t);
    }
}
