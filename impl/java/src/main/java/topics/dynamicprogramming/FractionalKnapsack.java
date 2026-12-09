// Fractional knapsack: fill a knapsack with the most value when items can be cut, by taking the best value per weight first.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class FractionalKnapsack {
    private FractionalKnapsack() {}

    private static final int WEIGHT = 0, VALUE = 1, TAKEN = 2; // the columns of the table

    /** What was packed: the weight taken of each item, and the value of it all. */
    public record Packed(int[] taken, double total) {}

    /** Items are named A, B, C, ... in input order. */
    public static String name(int k) {
        return String.valueOf((char) ('A' + k));
    }

    /** Return the weight taken of each item, and the value of what was taken. Weights are positive. */
    public static Packed fractionalKnapsack(int[] weights, int[] values, int capacity, Tracer t) {
        int n = weights.length;
        List<Integer> order = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            order.add(k);
        }
        // Best first; equal ratios stay in input order, because List.sort is a stable sort.
        // Item i comes first when values[i] / weights[i] > values[j] / weights[j]. Multiplying both sides
        // by the two weights compares the same thing with nothing rounded.
        order.sort((i, j) -> Long.compare((long) values[j] * weights[i], (long) values[i] * weights[j]));
        List<String> names = new ArrayList<>();
        for (int k : order) {
            names.add(name(k));
        }
        TracedGrid table = t.table("items", names, List.of("w", "v", "take"));
        for (int row = 0; row < n; row++) {
            table.set(row, WEIGHT, weights[order.get(row)]);
            table.set(row, VALUE, values[order.get(row)]);
        }

        int[] taken = new int[n];
        double total = 0.0;
        int room = capacity;
        t.set("room", room);
        for (int row = 0; row < n; row++) {
            int k = order.get(row);
            int weight = table.get(row, WEIGHT);
            int take = Math.min(weight, room);
            taken[k] = take;
            table.set(row, TAKEN, take);
            if (take == 0) {
                table.mark(row, TAKEN, "rejected"); // the knapsack is already full
                continue;
            }
            table.mark(row, TAKEN, "path");
            if (take < weight) {
                t.note("Item " + name(k) + " does not fit whole: take " + take + " of its " + weight
                        + ", and the same share of its value");
            }
            total += (double) values[k] * take / weight;
            room -= take;
            t.set("room", room);
            t.set("total value", total);
        }
        return new Packed(taken, total);
    }

    public static void run(Json input, Tracer t) {
        fractionalKnapsack(input.get("weights").asIntArray(), input.get("values").asIntArray(),
                input.get("capacity").asInt(), t);
    }
}
