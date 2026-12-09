// Combinations: every way to choose k of n values, by backtracking, skipping branches that cannot reach k.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class Combinations {
    private Combinations() {}

    /** Return every k-element subset of the values, each in the order the values appear. */
    public static List<List<Integer>> find(TracedArray a, Tracer t, int k) {
        TracedStack chosen = t.stack("chosen");
        List<List<Integer>> found = new ArrayList<>();
        choose(a, t, chosen, k, 0, new ArrayList<>(), found);
        a.range("candidates", 0, -1);
        return found;
    }

    /** The values in {@code picked} are chosen. Choose the rest from positions start and later. */
    private static void choose(TracedArray a, Tracer t, TracedStack chosen, int k, int start, List<Integer> picked,
            List<List<Integer>> found) {
        int need = k - picked.size();
        t.enter("choose", "start", start, "need", need);
        if (need == 0) {
            found.add(new ArrayList<>(picked)); // k values chosen: one combination
            t.set("combinations", found.size());
            t.set("latest", picked.stream().map(String::valueOf).collect(Collectors.joining(", ")));
            t.exit();
            return;
        }
        int n = a.size();
        a.range("candidates", start, n - 1);
        for (int i = start; i < n; i++) {
            if (n - i < need) {
                // Prune: fewer values are left than are still needed, so no choice from here can succeed.
                a.range("too few left", i, n - 1);
                a.range("too few left", 0, -1);
                break;
            }
            int value = a.get(i);
            picked.add(value);
            chosen.push(value);
            a.mark(i, "path");
            choose(a, t, chosen, k, i + 1, picked, found);
            a.range("candidates", start, n - 1);
            picked.remove(picked.size() - 1); // undo the choice, so the next value takes its place
            chosen.pop();
            a.mark(i, "idle");
        }
        t.exit();
    }

    public static void run(Json input, Tracer t) {
        TracedArray a = t.array("values", input.get("values"));
        t.legend("path", "Chosen");
        find(a, t, input.get("k").asInt());
    }
}
