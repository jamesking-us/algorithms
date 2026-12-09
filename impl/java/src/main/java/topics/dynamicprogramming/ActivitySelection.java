// Activity selection: fit the most activities into one room by always taking the one that finishes first.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public final class ActivitySelection {
    private ActivitySelection() {}

    private static final int START = 0, FINISH = 1; // the columns of the table

    /** Activities are named A, B, C, ... in input order. */
    public static String name(int k) {
        return String.valueOf((char) ('A' + k));
    }

    /**
     * Return the indices of a largest set of activities of which no two overlap.
     * Every activity finishes after it starts. One may start at the moment another finishes.
     */
    public static List<Integer> selectActivities(int[] starts, int[] finishes, Tracer t) {
        int n = starts.length;
        List<Integer> order = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            order.add(k);
        }
        // Earliest finish first; ties stay in input order, because List.sort is a stable sort.
        order.sort(Comparator.comparingInt(k -> finishes[k]));
        List<String> names = new ArrayList<>();
        for (int k : order) {
            names.add(name(k));
        }
        TracedGrid table = t.table("activities", names, List.of("from", "to"));
        for (int row = 0; row < n; row++) {
            table.set(row, START, starts[order.get(row)]);
            table.set(row, FINISH, finishes[order.get(row)]);
        }

        List<Integer> chosen = new ArrayList<>();
        int freeFrom = 0; // when the last chosen activity finishes
        for (int row = 0; row < n; row++) {
            int start = table.get(row, START);
            if (chosen.isEmpty() || start >= freeFrom) {
                chosen.add(order.get(row));
                freeFrom = table.get(row, FINISH);
                t.set("free from", freeFrom);
                table.mark(row, START, "path");
                table.mark(row, FINISH, "path");
            } else {
                table.mark(row, START, "rejected"); // it starts before the room is free
                table.mark(row, FINISH, "rejected");
            }
        }
        t.set("chosen", chosen.size());
        return chosen;
    }

    public static void run(Json input, Tracer t) {
        selectActivities(input.get("starts").asIntArray(), input.get("finishes").asIntArray(), t);
    }
}
