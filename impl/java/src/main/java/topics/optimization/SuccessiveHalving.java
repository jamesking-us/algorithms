// Successive halving: give every configuration a small training budget, keep the best scoring part,
// multiply the budget and repeat, so that most of the budget goes to the configurations that look best.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SuccessiveHalving {
    private SuccessiveHalving() {}

    /**
     * The score a configuration would reach after some epochs of training, without measurement noise:
     * it rises towards `finalScore`, quickly at first, at a rate set by `speed`.
     */
    public static double learningCurve(double finalScore, double speed, int epochs) {
        return finalScore * (1.0 - Fmath.exp(-speed * epochs));
    }

    /** A score as a whole number, for a bar; never below zero. */
    public static int rounded(double score) {
        return score > 0.0 ? (int) (score + 0.5) : 0;
    }

    /** The configurations in order of score, best first; equal scores keep their order. An insertion sort. */
    public static List<Integer> ranked(List<Integer> alive, double[] score) {
        List<Integer> order = new ArrayList<>(alive);
        for (int i = 1; i < order.size(); i++) {
            int moving = order.get(i);
            int j = i;
            while (j > 0 && score[order.get(j - 1)] < score[moving]) {
                order.set(j, order.get(j - 1));
                j--;
            }
            order.set(j, moving);
        }
        return order;
    }

    /** The configuration left at the end, the epochs spent in all, and the epochs each one was given. */
    public record Outcome(int winner, int spent, int[] trained) {}

    /**
     * Run the rungs until one configuration is left.
     *
     * <p>Training resumes where it stopped, so a configuration that is kept only costs the epochs it has not
     * had yet. At the full budget the best one left wins outright.
     */
    public static Outcome successiveHalving(double[] finals, double[] speeds, double noise, int keepPercent,
            int minBudget, int growth, int maxBudget, Prng prng, Tracer t) {
        int count = finals.length;
        TracedArray bars = t.array("score", new int[count]);
        TracedPlot chart = t.plot("budget", List.of("successive halving", "train all fully"), "rung", "epochs spent");
        double[] score = new double[count];
        int[] trained = new int[count]; // the epochs each configuration has had
        List<Integer> alive = new ArrayList<>();
        for (int config = 0; config < count; config++) {
            alive.add(config);
        }
        int budget = minBudget < maxBudget ? minBudget : maxBudget;
        int spent = 0;
        int rung = 0;
        while (true) {
            rung++;
            if (alive.size() == 1) {
                budget = maxBudget; // the last one left is trained to the end
            }
            t.set("rung", rung);
            t.set("epochs each", budget);
            for (int config : alive) {
                spent += budget - trained[config];
                trained[config] = budget;
                score[config] = learningCurve(finals[config], speeds[config], budget) + noise * prng.nextGaussian();
                bars.set(config, rounded(score[config]));
            }
            t.set("epochs spent", spent);
            chart.add("successive halving", rung, spent);
            chart.add("train all fully", rung, count * maxBudget);
            if (alive.size() == 1) {
                break;
            }
            int keep = alive.size() * keepPercent / 100;
            if (keep < 1 || budget == maxBudget) {
                keep = 1;
            }
            t.note("Rung " + rung + " is scored. Trained: " + alive.size() + ", kept: " + keep + ", eliminated: "
                    + (alive.size() - keep));
            List<Integer> order = ranked(alive, score);
            boolean[] kept = new boolean[count];
            for (int position = 0; position < keep; position++) {
                kept[order.get(position)] = true;
            }
            List<Integer> left = new ArrayList<>();
            for (int config : alive) {
                if (kept[config]) {
                    left.add(config);
                } else {
                    bars.mark(config, "rejected");
                }
            }
            alive = left;
            if (alive.size() == 1 && budget == maxBudget) {
                break;
            }
            budget = budget * growth < maxBudget ? budget * growth : maxBudget;
        }
        bars.mark(alive.get(0), "done");
        return new Outcome(alive.get(0), spent, trained);
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Eliminated");
        t.legend("done", "Winner");
        t.legend("target", "Best at the full budget");
        List<Json> configurations = input.get("configurations").asList();
        int count = configurations.size();
        double[] finals = new double[count];
        double[] speeds = new double[count];
        for (int config = 0; config < count; config++) {
            finals[config] = configurations.get(config).get(0).asDouble();
            speeds[config] = configurations.get(config).get(1).asDouble();
        }
        int maxBudget = input.get("max_budget").asInt();
        Outcome outcome = successiveHalving(finals, speeds, input.get("noise").asDouble(),
                input.get("keep_percent").asInt(), input.get("min_budget").asInt(), input.get("growth").asInt(),
                maxBudget, new Prng(input.get("seed").asLong()), t);
        int winner = outcome.winner();

        // What nobody running the search gets to see: every configuration trained to the end, without noise.
        double[] truth = new double[count];
        int[] shown = new int[count];
        for (int config = 0; config < count; config++) {
            truth[config] = learningCurve(finals[config], speeds[config], maxBudget);
            shown[config] = rounded(truth[config]);
        }
        int best = 0;
        for (int config = 1; config < count; config++) {
            if (truth[config] > truth[best]) {
                best = config;
            }
        }
        TracedArray reveal = t.array("score at the full budget", shown);
        reveal.mark(best, "target");
        reveal.mark(winner, "done");
        int full = count * maxBudget;
        if (winner == best) {
            t.note("Configuration " + winner + " won and is also the best at the full budget. "
                    + "The search spent " + outcome.spent() + " epochs; training all " + count + " fully takes " + full);
        } else {
            t.note("Configuration " + winner + " won with " + rounded(truth[winner])
                    + " at the full budget, but configuration " + best + " would have reached " + rounded(truth[best])
                    + ": it was eliminated after " + outcome.trained()[best] + " of " + maxBudget + " epochs. "
                    + "The search spent " + outcome.spent() + " epochs; training all " + count + " fully takes " + full);
        }
    }
}
