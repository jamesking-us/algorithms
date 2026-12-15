// pass@k and pass^k: run every task of an eval several times and ask two questions of the first k
// attempts. pass@k is the share of tasks where at least one of them passed; pass^k is the share where
// all of them passed. As k grows the first can only climb and the second can only fall.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class PassAtK {
    private PassAtK() {}

    /** The two curves, as counts of tasks for k = 1, 2, ... */
    public record Curves(int[] atLeastOne, int[] everyTime) {}

    /**
     * A stand-in for running an agent: attempt j at task i passes with probability rates[i] percent.
     * Fill the grid, one row per task, and return the outcomes.
     */
    public static boolean[][] noisyAttempts(int[] rates, int attempts, Prng prng, TracedGrid grid) {
        boolean[][] outcomes = new boolean[rates.length][attempts];
        for (int task = 0; task < rates.length; task++) {
            for (int attempt = 0; attempt < attempts; attempt++) {
                boolean passed = prng.nextInt(100) < rates[task];
                grid.set(task, attempt, passed ? 1 : 0);
                grid.mark(task, attempt, passed ? "done" : "rejected");
                outcomes[task][attempt] = passed;
            }
        }
        return outcomes;
    }

    /**
     * For k = 1 .. the number of attempts, count the tasks with at least one pass among their first k
     * attempts, and the tasks whose first k attempts all passed. Return the two lists of counts.
     */
    public static Curves passCurves(TracedGrid grid, Tracer t) {
        int tasks = grid.rows();
        int attempts = grid.cols();
        List<String> columns = new ArrayList<>();
        for (int k = 1; k <= attempts; k++) {
            columns.add("k=" + k);
        }
        TracedGrid byK = t.table("tasks counted", List.of("pass@k", "pass^k"), columns);
        TracedPlot chart = t.plot("share of tasks", List.of("pass@k", "pass^k"), "k", "share of tasks");
        boolean[] anyPassed = new boolean[tasks]; // so far, over attempts 1..k
        boolean[] allPassed = new boolean[tasks];
        Arrays.fill(allPassed, true);
        int[] atLeastOne = new int[attempts];
        int[] everyTime = new int[attempts];
        for (int k = 1; k <= attempts; k++) {
            t.set("k", k);
            int some = 0;
            int every = 0;
            for (int task = 0; task < tasks; task++) {
                boolean passed = grid.get(task, k - 1) == 1;
                anyPassed[task] = anyPassed[task] || passed;
                allPassed[task] = allPassed[task] && passed;
                if (anyPassed[task]) {
                    some++;
                }
                if (allPassed[task]) {
                    every++;
                }
            }
            byK.set(0, k - 1, some);
            byK.set(1, k - 1, every);
            chart.add("pass@k", k, (double) some / tasks);
            chart.add("pass^k", k, (double) every / tasks);
            atLeastOne[k - 1] = some;
            everyTime[k - 1] = every;
        }
        return new Curves(atLeastOne, everyTime);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Pass");
        t.legend("rejected", "Fail");
        int[] rates = input.get("rates").asIntArray();
        int attempts = input.get("attempts").asInt();
        int tasks = rates.length;
        List<String> rows = new ArrayList<>();
        List<String> columns = new ArrayList<>();
        for (int i = 1; i <= tasks; i++) {
            rows.add("task " + i);
        }
        for (int j = 1; j <= attempts; j++) {
            columns.add(String.valueOf(j));
        }
        TracedGrid grid = t.table("attempts", rows, columns);
        noisyAttempts(rates, attempts, new Prng(input.get("seed").asLong()), grid);
        Curves curves = passCurves(grid, t);
        t.note("With one attempt " + curves.atLeastOne()[0] + " of " + tasks + " tasks pass. With " + attempts
                + " attempts, " + curves.atLeastOne()[attempts - 1] + " pass at least once (pass@" + attempts + ") and "
                + curves.everyTime()[attempts - 1] + " pass every time (pass^" + attempts + ")");
    }
}
