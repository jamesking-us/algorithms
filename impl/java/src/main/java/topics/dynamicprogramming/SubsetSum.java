// Subset sum: can some of the numbers be chosen so that they add up to the target?
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Optional;

public final class SubsetSum {
    private SubsetSum() {}

    /** Return the indices of values that add up to target, or nothing if no subset does. */
    public static Optional<List<Integer>> solve(int[] values, int target, Tracer t) {
        int n = values.length;
        List<String> rowLabels = new ArrayList<>();
        rowLabels.add("none");
        for (int v : values) {
            rowLabels.add(String.valueOf(v));
        }
        List<String> colLabels = new ArrayList<>();
        for (int s = 0; s <= target; s++) {
            colLabels.add(String.valueOf(s));
        }
        TracedGrid dp = t.table("dp", rowLabels, colLabels);
        dp.set(0, 0, 1); // choosing nothing adds up to 0
        for (int s = 1; s <= target; s++) {
            dp.set(0, s, 0);
        }

        for (int i = 1; i <= n; i++) {
            int value = values[i - 1];
            for (int s = 0; s <= target; s++) {
                int reachable = dp.get(i - 1, s); // without this number
                if (reachable == 0 && value <= s) {
                    reachable = dp.get(i - 1, s - value); // with this number
                }
                dp.set(i, s, reachable);
            }
        }

        if (dp.value(n, target) == 0) {
            t.note("No subset adds up to the target");
            return Optional.empty();
        }

        // Walk back from the corner: a number is needed only where the cell above holds 0.
        List<Integer> chosen = new ArrayList<>();
        int s = target;
        for (int i = n; i > 0; i--) {
            if (dp.value(i - 1, s) == 1) {
                dp.mark(i, s, "visited");
            } else {
                dp.mark(i, s, "path");
                chosen.add(i - 1);
                s -= values[i - 1];
            }
        }
        Collections.reverse(chosen);
        return Optional.of(chosen);
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("values").asIntArray(), input.get("target").asInt(), t);
    }
}
