// Model routing by cascade: every request goes to a cheap model first, which answers and says how
// confident it is. If the confidence is below a threshold the request escalates to a costly model, and its
// answer is used instead. Sweeping the threshold trades cost against accuracy, and how good the trade is
// depends on whether the cheap model's confidence can be trusted.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ModelCascade {
    private ModelCascade() {}

    private static final int DIFFICULTY = 0; // the rows of the table of requests
    private static final int CONFIDENCE = 1;
    private static final int CHEAP_RIGHT = 2;
    private static final int COSTLY_RIGHT = 3;
    private static final int ESCALATED = 0; // the columns of the sweep
    private static final int COST = 1;
    private static final int CORRECT = 2;

    /** What one threshold gives: how many requests escalated, the total cost, the correct answers. */
    public record Result(int escalated, int cost, int correct) {}

    /**
     * Stand-ins for the two models. The cheap one is right with probability (100 - difficulty) percent;
     * its confidence is 100 - difficulty give or take 10 if it is trustworthy, or a high number that has
     * nothing to do with the difficulty if it is overconfident. The costly one is right costlyAccuracy
     * percent of the time whatever the difficulty.
     */
    public static void standInModels(int[] difficulties, boolean overconfident, int costlyAccuracy, Prng prng,
            TracedGrid requests) {
        for (int r = 0; r < difficulties.length; r++) {
            int difficulty = difficulties[r];
            boolean cheapRight = prng.nextInt(100) >= difficulty;
            int noise = prng.nextInt(21);
            int confidence = overconfident ? 75 + noise : 100 - difficulty + noise - 10;
            confidence = Math.max(0, Math.min(99, confidence));
            boolean costlyRight = prng.nextInt(100) < costlyAccuracy;
            requests.set(DIFFICULTY, r, difficulty);
            requests.set(CONFIDENCE, r, confidence);
            requests.set(CHEAP_RIGHT, r, cheapRight ? 1 : 0);
            requests.set(COSTLY_RIGHT, r, costlyRight ? 1 : 0);
        }
    }

    /**
     * Route every request at one threshold. Return how many escalated, the total cost and the number of
     * correct answers.
     */
    public static Result cascade(TracedGrid requests, int threshold, int cheapCost, int costlyCost) {
        int escalated = 0;
        int cost = 0;
        int correct = 0;
        for (int r = 0; r < requests.cols(); r++) {
            cost += cheapCost; // the cheap model always runs
            if (requests.value(CONFIDENCE, r) < threshold) {
                escalated++;
                cost += costlyCost;
                correct += requests.value(COSTLY_RIGHT, r);
                requests.mark(CONFIDENCE, r, "frontier");
            } else {
                correct += requests.value(CHEAP_RIGHT, r);
            }
        }
        return new Result(escalated, cost, correct);
    }

    /** Run the cascade at each threshold in turn, lowest first, and chart cost against accuracy. */
    public static List<Result> sweep(TracedGrid requests, int[] thresholds, int cheapCost, int costlyCost,
            TracedGrid table, TracedPlot chart, Tracer t) {
        List<Result> results = new ArrayList<>();
        int n = requests.cols();
        for (int threshold : thresholds) {
            t.set("threshold", threshold);
            Result result = cascade(requests, threshold, cheapCost, costlyCost);
            int row = table.addRow("below " + threshold);
            table.set(row, ESCALATED, result.escalated());
            table.set(row, COST, result.cost());
            table.set(row, CORRECT, result.correct());
            chart.add("cascade", result.cost(), (double) result.correct() / n);
            results.add(result);
        }
        return results;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Escalated");
        t.legend("done", "Chosen threshold");
        int[] difficulties = input.get("difficulties").asIntArray();
        int[] thresholds = input.get("thresholds").asIntArray();
        int n = difficulties.length;
        List<String> columns = new ArrayList<>();
        for (int r = 1; r <= n; r++) {
            columns.add(String.valueOf(r));
        }
        TracedGrid requests =
                t.table("requests", List.of("difficulty", "confidence", "cheap right", "costly right"), columns);
        standInModels(difficulties, input.get("overconfident").asBoolean(), input.get("costly_accuracy").asInt(),
                new Prng(input.get("seed").asLong()), requests);
        TracedGrid table = t.table("sweep", List.of(), List.of("escalated", "cost", "correct"));
        TracedPlot chart = t.plot("cost against accuracy", List.of("cascade", "straight line"), "total cost (cents)",
                "share correct");
        List<Result> results = sweep(requests, thresholds, input.get("cheap_cost").asInt(),
                input.get("costly_cost").asInt(), table, chart, t);
        // The straight line between the two ends is what escalating requests at random would give.
        Result first = results.get(0);
        Result last = results.get(results.size() - 1);
        chart.add("straight line", first.cost(), (double) first.correct() / n);
        chart.add("straight line", last.cost(), (double) last.correct() / n);
        int best = 0; // the cheapest threshold whose accuracy is within one answer of the best
        int most = 0;
        for (Result result : results) {
            most = Math.max(most, result.correct());
        }
        while (results.get(best).correct() < most - 1) {
            best++;
        }
        table.mark(best, CORRECT, "done");
        if (best == results.size() - 1) {
            t.note("Escalating everything costs " + last.cost() + " cents for " + last.correct() + " of " + n
                    + " correct. No lower threshold comes within one answer of that: this confidence does not "
                    + "pick out the requests that need the costly model");
        } else {
            t.note("Escalating everything costs " + last.cost() + " cents for " + last.correct() + " of " + n
                    + " correct. Escalating only below " + thresholds[best] + " costs " + results.get(best).cost()
                    + " cents for " + results.get(best).correct() + " correct");
        }
    }
}
