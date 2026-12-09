// Linear search: look at every element in turn until the target turns up.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class LinearSearch {
    private LinearSearch() {}

    /** Return the index of the first element equal to target, or -1 if there is none. */
    public static int search(TracedArray a, Tracer t, int target) {
        t.set("target", target);
        for (int i = 0; i < a.size(); i++) {
            a.pointer("i", i);
            if (a.get(i) == target) {
                a.mark(i, "path");
                return i;
            }
            a.mark(i, "rejected");
        }
        a.pointer("i", -1);
        t.note("Every element was checked: the target is not in the array");
        return -1;
    }

    public static void run(Json input, Tracer t) {
        search(t.array("a", input.get("values")), t, input.get("target").asInt());
    }
}
