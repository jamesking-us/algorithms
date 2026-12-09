// Job sequencing with deadlines: earn the most by doing the best jobs, each in the latest free slot it allows.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class JobSequencing {
    private JobSequencing() {}

    private static final int DEADLINE = 0, PROFIT = 1, SLOT = 2; // the columns of the jobs table

    /** Jobs are named A, B, C, ... in input order. */
    public static String name(int k) {
        return String.valueOf((char) ('A' + k));
    }

    /**
     * Each job takes one unit of time and earns its profit if it is done by its deadline.
     * Return the job done in each time slot 1, 2, ... (by input index), or -1 for an idle slot.
     *
     * <p>There is at least one job, every deadline is at least 1, and every profit is positive.
     */
    public static int[] sequence(int[] deadlines, int[] profits, Tracer t) {
        int n = deadlines.length;
        List<Integer> order = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            order.add(k);
        }
        // Most profitable first; ties stay in input order, because List.sort is a stable sort.
        order.sort((i, j) -> Integer.compare(profits[j], profits[i]));
        List<String> names = new ArrayList<>();
        for (int k : order) {
            names.add(name(k));
        }
        TracedGrid jobs = t.table("jobs", names, List.of("deadline", "profit", "slot"));
        for (int row = 0; row < n; row++) {
            jobs.set(row, DEADLINE, deadlines[order.get(row)]);
            jobs.set(row, PROFIT, profits[order.get(row)]);
        }
        int last = Arrays.stream(deadlines).max().orElseThrow();
        List<String> slotNames = new ArrayList<>();
        for (int s = 1; s <= last; s++) {
            slotNames.add(String.valueOf(s));
        }
        TracedGrid slots = t.table("slots", List.of("profit"), slotNames); // an empty slot reads 0

        int[] doneIn = new int[last];
        Arrays.fill(doneIn, -1);
        int total = 0;
        for (int row = 0; row < n; row++) {
            int deadline = jobs.get(row, DEADLINE);
            int profit = jobs.get(row, PROFIT);
            // The latest free slot by the deadline, which leaves the earlier slots for jobs due sooner.
            int slot = deadline;
            while (slot >= 1 && slots.get(0, slot - 1) != 0) {
                slot--;
            }
            if (slot >= 1) {
                slots.set(0, slot - 1, profit);
                jobs.set(row, SLOT, slot);
                jobs.mark(row, PROFIT, "path");
                doneIn[slot - 1] = order.get(row);
                total += profit;
                t.set("profit", total);
            } else {
                jobs.mark(row, PROFIT, "rejected"); // every slot up to its deadline is taken
            }
        }
        return doneIn;
    }

    public static void run(Json input, Tracer t) {
        sequence(input.get("deadlines").asIntArray(), input.get("profits").asIntArray(), t);
    }
}
