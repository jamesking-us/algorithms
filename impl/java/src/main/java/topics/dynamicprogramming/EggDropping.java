// Egg dropping: the fewest drops that always find the highest floor an egg survives, with a few eggs to break.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class EggDropping {
    private EggDropping() {}

    /** Words for the floors from low to high that are still to be tested. */
    private static String span(int low, int high) {
        if (low > high) {
            return "nothing is left to test";
        }
        if (low == high) {
            return "floor " + low + " is left to test";
        }
        return "floors " + low + " to " + high + " are left to test";
    }

    /** Return the fewest drops that are always enough, however the eggs land, with this many eggs and floors. */
    public static int solve(int eggs, int floors, Tracer t) {
        List<String> rowLabels = new ArrayList<>();
        rowLabels.add("1 egg");
        for (int e = 2; e <= eggs; e++) {
            rowLabels.add(e + " eggs");
        }
        List<String> colLabels = new ArrayList<>();
        for (int f = 0; f <= floors; f++) {
            colLabels.add(String.valueOf(f));
        }
        TracedGrid drops = t.table("drops", rowLabels, colLabels);
        // drops[e - 1][f]: the fewest drops that are always enough with e eggs and f floors to test
        int[][] first = new int[eggs][floors + 1]; // the floor that strategy drops from first
        for (int e = 1; e <= eggs; e++) {
            drops.set(e - 1, 0, 0); // no floors to test: no drops
        }
        for (int f = 1; f <= floors; f++) {
            drops.set(0, f, f); // one egg: try every floor from the bottom up
            first[0][f] = 1;
        }

        for (int e = 2; e <= eggs; e++) {
            for (int f = 1; f <= floors; f++) {
                int best = -1;
                for (int x = 1; x <= f; x++) { // drop from floor x of the f
                    int breaks = drops.get(e - 2, x - 1); // it breaks: the x - 1 floors below remain, with one egg fewer
                    int survives = drops.get(e - 1, f - x); // it survives: the f - x floors above remain
                    int worst = 1 + Math.max(breaks, survives);
                    if (best == -1 || worst < best) {
                        best = worst;
                        first[e - 1][f] = x;
                    }
                }
                drops.set(e - 1, f, best);
            }
        }
        int fewest = drops.value(eggs - 1, floors);
        t.set("fewest drops", fewest);

        // Follow the strategy down its worst case: each drop goes the way that leaves more drops to make.
        int eggsLeft = eggs;
        int floorsLeft = floors;
        int safe = 0; // floors safe + 1 to safe + floorsLeft are still in question
        while (floorsLeft > 0) {
            int x = first[eggsLeft - 1][floorsLeft];
            drops.mark(eggsLeft - 1, floorsLeft, "path");
            int floor = safe + x;
            if (eggsLeft > 1 && drops.value(eggsLeft - 2, x - 1) > drops.value(eggsLeft - 1, floorsLeft - x)) {
                t.note("Drop from floor " + floor + ". Worst case: it breaks, and " + span(safe + 1, floor - 1)
                        + " with one egg fewer");
                eggsLeft -= 1;
                floorsLeft = x - 1;
            } else {
                t.note("Drop from floor " + floor + ". Worst case: it survives, and " + span(floor + 1, safe + floorsLeft));
                safe = floor;
                floorsLeft -= x;
            }
        }
        drops.mark(eggsLeft - 1, floorsLeft, "path");
        return fewest;
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("eggs").asInt(), input.get("floors").asInt(), t);
    }
}
