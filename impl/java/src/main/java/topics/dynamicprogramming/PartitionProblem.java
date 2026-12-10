// Partition problem: split the numbers into two groups with equal sums, by subset sum to half the total.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PartitionProblem {
    private PartitionProblem() {}

    /** Put every value in first or second so that both add up to the same. Return false if that cannot be done. */
    public static boolean partition(TracedArray values, TracedList first, TracedList second, Tracer t) {
        int n = values.size();
        int total = 0;
        for (int i = 0; i < n; i++) {
            total += values.get(i);
        }
        t.set("total", total);
        if (total % 2 == 1) {
            t.note("The total " + total + " is odd: no two groups of whole numbers can have equal sums");
            return false;
        }
        int half = total / 2;
        t.set("half", half);

        // reach[i][s] is 1 if some of the first i values add up to exactly s.
        List<String> rowLabels = new ArrayList<>();
        List<String> colLabels = new ArrayList<>();
        rowLabels.add("none");
        for (int i = 0; i < n; i++) {
            rowLabels.add(String.valueOf(values.peek(i)));
        }
        for (int s = 0; s <= half; s++) {
            colLabels.add(String.valueOf(s));
        }
        TracedGrid reach = t.table("reach", rowLabels, colLabels);
        reach.set(0, 0, 1); // no values add up to 0
        for (int s = 1; s <= half; s++) {
            reach.set(0, s, 0);
        }
        for (int i = 1; i <= n; i++) {
            int value = values.peek(i - 1);
            values.pointer("i", i - 1);
            for (int s = 0; s <= half; s++) {
                int reachable = reach.get(i - 1, s); // leave the value out
                if (reachable == 0 && value <= s) {
                    reachable = reach.get(i - 1, s - value); // put the value in
                }
                reach.set(i, s, reachable);
            }
        }
        values.pointer("i", -1);

        if (reach.value(n, half) == 0) {
            t.note("No group of the values adds up to " + half);
            return false;
        }

        // Walk back from the corner. Where the cell above also holds 1, the value was not needed.
        int s = half;
        for (int i = n; i > 0; i--) {
            if (reach.value(i - 1, s) == 1) {
                reach.mark(i, s, "visited");
                values.mark(i - 1, "visited");
                second.append(values.peek(i - 1));
            } else {
                reach.mark(i, s, "path");
                values.mark(i - 1, "path");
                first.append(values.peek(i - 1));
                s -= values.peek(i - 1);
            }
        }
        return true;
    }

    public static void run(Json input, Tracer t) {
        TracedArray values = t.array("values", input.get("values"));
        TracedList first = t.list("first group");
        TracedList second = t.list("second group");
        partition(values, first, second, t);
    }
}
