// Unbounded knapsack: the most valuable load that fits, when every item can be taken as often as you like.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class UnboundedKnapsack {
    private UnboundedKnapsack() {}

    /** Return the items, by index and with repeats, of a most valuable load whose total weight fits in capacity. */
    public static List<Integer> solve(TracedArray weights, TracedArray values, int capacity, Tracer t) {
        int n = weights.size();
        TracedArray best = t.array("best", new int[capacity + 1]); // best[c]: the most value that fits in capacity c

        for (int c = 1; c <= capacity; c++) {
            best.pointer("capacity", c);
            int top = 0; // leave the knapsack empty
            for (int k = 0; k < n; k++) {
                int weight = weights.get(k);
                if (weight <= c) {
                    int rest = best.get(c - weight); // fill what is left after one copy of item k
                    int value = values.get(k);
                    if (rest + value > top) {
                        top = rest + value;
                    }
                }
            }
            best.set(c, top);
        }
        best.pointer("capacity", -1);
        t.set("best value", best.peek(capacity));

        // Walk back: at each capacity find an item whose copy, added to the best for what remains, gives the best.
        List<Integer> taken = new ArrayList<>();
        int c = capacity;
        while (c > 0) {
            int found = -1;
            for (int k = 0; k < n; k++) {
                int weight = weights.peek(k);
                if (weight <= c && best.peek(c - weight) + values.peek(k) == best.peek(c)) {
                    found = k;
                    break;
                }
            }
            if (found == -1) {
                break; // nothing fits in what is left
            }
            best.mark(c, "path");
            weights.mark(found, "path");
            values.mark(found, "path");
            taken.add(found);
            c -= weights.peek(found);
        }
        if (c > 0) {
            t.set("left empty", c);
        }
        t.set("items", taken.stream().map(String::valueOf).collect(Collectors.joining(", ")));
        return taken;
    }

    public static void run(Json input, Tracer t) {
        TracedArray weights = t.array("weights", input.get("weights"));
        TracedArray values = t.array("values", input.get("values"));
        solve(weights, values, input.get("capacity").asInt(), t);
    }
}
