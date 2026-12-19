// Split conformal prediction: turning a classifier's scores into sets of classes with a coverage promise.
//
// A calibration set the classifier has not seen gives one number per example: how far the classifier was from
// being sure of the true class. A high quantile of those numbers becomes a threshold, and for a new example
// every class that is not further off than the threshold goes into the prediction set. If the new examples
// are like the calibration ones, the true class is in the set at least as often as was asked for.
//
// The classifier itself is a stand-in: its scores are generated, stronger for the true class, plus noise.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ConformalPrediction {
    private ConformalPrediction() {}

    /** A threshold no score can exceed: every class is included. */
    static final double EVERYTHING = 2.0;

    static double[] softmax(double[] logits) {
        double[] exps = new double[logits.length];
        for (int k = 0; k < logits.length; k++) {
            exps[k] = Fmath.exp(logits[k]);
        }
        double total = 0.0;
        for (double e : exps) {
            total += e;
        }
        for (int k = 0; k < exps.length; k++) {
            exps[k] /= total;
        }
        return exps;
    }

    /** One example: its true class, and the probabilities the stand-in classifier gives to each class. */
    static final class Example {
        final int label;
        final double[] probabilities;

        Example(Prng prng, int classes, double strength) {
            label = prng.nextInt(classes);
            double[] logits = new double[classes];
            for (int k = 0; k < classes; k++) {
                double noise = prng.nextGaussian();
                logits[k] = (k == label ? strength : 0.0) + noise;
            }
            probabilities = softmax(logits);
        }

        /** The non-conformity score of class k: 1 minus its probability. Small means "fits well". */
        double score(int k) {
            return 1.0 - probabilities[k];
        }
    }

    /** A sorted copy, smallest first, by insertion sort. */
    static double[] inOrder(double[] scores) {
        double[] ordered = scores.clone();
        for (int a = 1; a < ordered.length; a++) {
            int b = a;
            while (b > 0 && ordered[b] < ordered[b - 1]) {
                double held = ordered[b];
                ordered[b] = ordered[b - 1];
                ordered[b - 1] = held;
                b--;
            }
        }
        return ordered;
    }

    /**
     * Which of the sorted calibration scores to use: the ⌈(count + 1)·target/100⌉-th smallest.
     *
     * <p>The "+ 1" stands for the new example itself; without it the sets come out slightly too small.
     */
    static int rankNeeded(int count, int target) {
        return ((count + 1) * target + 99) / 100;
    }

    static double thresholdFrom(double[] ordered, int rank) {
        return rank <= ordered.length ? ordered[rank - 1] : EVERYTHING;
    }

    private static int hundredths(double x) {
        return (int) (x * 100.0 + 0.5);
    }

    public static void run(Json input, Tracer t) {
        List<String> names = new ArrayList<>();
        for (Json name : input.get("classes").asList()) {
            names.add(name.asString());
        }
        int classes = names.size();
        int target = input.get("target").asInt();
        int count = input.get("calibration").asInt();
        int tests = input.get("test").asInt();
        int runs = input.get("runs").asInt();
        int shown = input.get("shown").asInt();
        int every = input.get("every").asInt();
        double strength = input.get("strength").asDouble();
        double testStrength = input.get("test_strength").asDouble();
        boolean shifted = testStrength != strength;
        Prng prng = new Prng(input.get("seed").asLong());
        t.legend("active", "In the prediction set");
        t.legend("target", "True class left out");
        t.set("coverage asked for %", target);
        t.set("calibration points", count);

        TracedGrid table = null;
        TracedPlot coverage = null;
        TracedPlot sizes = null;
        TracedGrid summary = null;
        int lowest = tests; // the fewest and the most test sets that any one run covered
        int highest = 0;
        int coveredOverall = 0;
        for (int attempt = 0; attempt < runs; attempt++) {
            // Calibrate: score every calibration example by its true class, and read off the threshold.
            double[] scores = new double[count];
            for (int n = 0; n < count; n++) {
                Example example = new Example(prng, classes, strength);
                scores[n] = example.score(example.label);
            }
            double[] ordered = inOrder(scores);
            int rank = rankNeeded(count, target);
            double threshold = thresholdFrom(ordered, rank);
            if (attempt == 0) {
                TracedPlot ranks = t.plot(
                        "calibration scores", List.of("sorted scores", "threshold"), "rank", "calibration score");
                for (int k = 0; k < count; k++) {
                    ranks.add("sorted scores", k + 1, ordered[k]);
                }
                t.set("rank needed", rank);
                if (rank <= count) {
                    ranks.add("threshold", 1, threshold);
                    ranks.add("threshold", count, threshold);
                    t.set("threshold", threshold);
                    t.note("The calibration scores in order: the threshold is score number " + rank + " of " + count
                            + ", so " + rank + " of the " + count + " fall at or below it");
                } else {
                    t.note(count + " calibration points are too few for " + target + "%: the rank needed, " + rank
                            + ", is past the end, so every class has to go into every set");
                }
                List<String> columns = new ArrayList<>(names);
                columns.add("set size");
                table = t.table("test points", List.of(), columns);
                coverage = t.plot("coverage", List.of("covered so far", "asked for"), "test points", "coverage %");
                sizes = t.plot("set size", List.of("average set size"), "test points", "classes per set");
                coverage.add("asked for", 0, target);
                coverage.add("asked for", tests, target);
            }

            // Predict: a class goes into the set when its score is within the threshold.
            int covered = 0;
            int sizeTotal = 0;
            for (int j = 0; j < tests; j++) {
                Example example = new Example(prng, classes, testStrength);
                int size = 0;
                boolean holdsTruth = false;
                int row = -1;
                if (attempt == 0 && j < shown) {
                    row = table.addRow((j + 1) + " " + names.get(example.label));
                }
                for (int k = 0; k < classes; k++) {
                    boolean inside = example.score(k) <= threshold;
                    if (inside) {
                        size++;
                        if (k == example.label) {
                            holdsTruth = true;
                        }
                    }
                    if (row >= 0) {
                        table.set(row, k, hundredths(example.probabilities[k]));
                        if (inside) {
                            table.mark(row, k, "active");
                        } else if (k == example.label) {
                            table.mark(row, k, "target");
                        }
                    }
                }
                if (row >= 0) {
                    table.set(row, classes, size);
                }
                if (holdsTruth) {
                    covered++;
                }
                sizeTotal += size;
                if (attempt == 0 && ((j + 1) % every == 0 || j + 1 == tests)) {
                    coverage.add("covered so far", j + 1, covered * 100.0 / (j + 1));
                    sizes.add("average set size", j + 1, (double) sizeTotal / (j + 1));
                }
            }

            if (covered < lowest) {
                lowest = covered;
            }
            if (covered > highest) {
                highest = covered;
            }
            coveredOverall += covered;
            if (attempt == 0) {
                t.set("coverage %", covered * 100.0 / tests);
                t.set("average set size", (double) sizeTotal / tests);
            }
            if (runs > 1) {
                if (attempt == 0) {
                    summary = t.table("runs", List.of(), List.of("threshold", "coverage %", "average set size"));
                    t.note("That was one calibration set. " + (runs - 1)
                            + " more runs follow, each with fresh calibration and test points");
                }
                int line = summary.addRow("run " + (attempt + 1));
                if (rank <= count) {
                    summary.setReal(line, 0, threshold);
                } else {
                    summary.setText(line, 0, "none");
                }
                summary.setReal(line, 1, covered * 100.0 / tests);
                summary.setReal(line, 2, (double) sizeTotal / tests);
                if (covered * 100 < target * tests) {
                    summary.mark(line, 1, "target");
                }
            }
        }

        int total = tests * runs;
        boolean met = coveredOverall * 100 >= target * total;
        String held = coveredOverall + " of the " + total + " test sets hold the true class";
        if (runs > 1) {
            t.set("coverage over all runs %", coveredOverall * 100.0 / total);
            t.note("Between " + lowest + " and " + highest + " of each run's " + tests
                    + " test sets hold the true class: with " + count
                    + " calibration points the threshold is partly luck");
        }
        if (met && runs > 1) {
            t.note("Over all the runs " + held + "; " + target
                    + "% was asked for. The promise is about this average, not about any one run");
        } else if (met) {
            t.note(held + "; " + target + "% was asked for");
        } else if (shifted) {
            t.note("The test points are not like the calibration points, so the promise no longer applies: only "
                    + held + ", short of " + target + "%");
        } else {
            t.note(held + ", below " + target
                    + "%: the promise is an average over calibration sets, and a single test set can fall either side");
        }
    }
}
