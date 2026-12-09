// 0/1 knapsack: the most valuable set of items that fits, where each item is taken or left.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class Knapsack01 {
    private Knapsack01() {}

    /** Return the indices of a most valuable set of items whose total weight fits in capacity. */
    public static List<Integer> solve(int[] weights, int[] values, int capacity, Tracer t) {
        int n = weights.length;
        List<String> rowLabels = new ArrayList<>();
        rowLabels.add("none");
        for (int k = 0; k < n; k++) {
            rowLabels.add("w" + weights[k] + " v" + values[k]);
        }
        List<String> colLabels = new ArrayList<>();
        for (int c = 0; c <= capacity; c++) {
            colLabels.add(String.valueOf(c));
        }
        TracedGrid dp = t.table("dp", rowLabels, colLabels);
        for (int c = 0; c <= capacity; c++) {
            dp.set(0, c, 0); // with no items to choose from, the knapsack is worth nothing
        }

        for (int i = 1; i <= n; i++) {
            int weight = weights[i - 1];
            int value = values[i - 1];
            for (int c = 0; c <= capacity; c++) {
                int skip = dp.get(i - 1, c);
                if (weight > c) {
                    dp.set(i, c, skip); // the item does not fit
                } else {
                    int rest = dp.get(i - 1, c - weight);
                    dp.set(i, c, Math.max(skip, rest + value));
                }
            }
        }
        t.set("best value", dp.value(n, capacity));

        // Walk back from the corner: a value that differs from the one above means the item was taken.
        List<Integer> taken = new ArrayList<>();
        int c = capacity;
        for (int i = n; i > 0; i--) {
            if (dp.value(i, c) != dp.value(i - 1, c)) {
                dp.mark(i, c, "path");
                taken.add(i - 1);
                c -= weights[i - 1];
            } else {
                dp.mark(i, c, "visited");
            }
        }
        Collections.reverse(taken);
        return taken;
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("weights").asIntArray(), input.get("values").asIntArray(), input.get("capacity").asInt(), t);
    }
}
