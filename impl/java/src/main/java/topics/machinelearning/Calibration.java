// Calibration: does a classifier that says "90% sure" turn out right 90% of the time?
//
// The predictions are sorted into bins by confidence, and each bin's mean confidence is compared with the
// share of its predictions that were right: the reliability diagram. The expected calibration error (ECE)
// is the average gap. Temperature scaling then divides every score by one number T, chosen to minimise the
// negative log-likelihood, and the diagram is drawn again. The predictions are made up by a stated rule.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Calibration {
    private Calibration() {}

    private static final double GOLDEN = 0.6180339887498949; // (sqrt(5) - 1) / 2

    /** What the stand-in classifier said, and whether each prediction turned out right. */
    record Predictions(double[] scores, boolean[] right) {}

    /**
     * The stand-in classifier. Each prediction has a true margin m: it is right with probability sigmoid(m).
     * What the classifier reports is a distorted score: m times a factor ("scale"), or m * m / pivot ("twist"),
     * which is too small below the pivot and too large above it.
     */
    static Predictions makePredictions(Prng prng, int count, double maxMargin, Json rule) {
        double[] scores = new double[count];
        boolean[] right = new boolean[count];
        boolean scale = rule.get("kind").asString().equals("scale");
        for (int k = 0; k < count; k++) {
            double margin = maxMargin * prng.nextDouble();
            double chance = prng.nextDouble();
            right[k] = chance < Fmath.sigmoid(margin);
            if (scale) {
                scores[k] = margin * rule.get("factor").asDouble();
            } else {
                scores[k] = margin * margin / rule.get("pivot").asDouble();
            }
        }
        return new Predictions(scores, right);
    }

    /** log(sigmoid(x)), arranged so that neither tail overflows. */
    static double logSigmoid(double x) {
        if (x >= 0.0) {
            return -Fmath.log(1.0 + Fmath.exp(-x));
        }
        return x - Fmath.log(1.0 + Fmath.exp(x));
    }

    /** The mean of -log(probability given to what actually happened), with every score divided by T. */
    static double negativeLogLikelihood(Predictions made, double temperature) {
        double total = 0.0;
        for (int k = 0; k < made.scores().length; k++) {
            double scaled = made.scores()[k] / temperature;
            total -= made.right()[k] ? logSigmoid(scaled) : logSigmoid(-scaled);
        }
        return total / made.scores().length;
    }

    /** Predictions grouped by confidence, in equal slices of the range from 0.5 to 1. */
    static final class Bins {
        final int[] count;
        final double[] confidence; // the sum of the confidences in the bin
        final int[] right;
        final int total;

        Bins(Predictions made, double temperature, int bins) {
            count = new int[bins];
            confidence = new double[bins];
            right = new int[bins];
            total = made.scores().length;
            for (int k = 0; k < total; k++) {
                double c = Fmath.sigmoid(made.scores()[k] / temperature);
                int b = Math.min(bins - 1, (int) ((c - 0.5) * 2.0 * bins));
                count[b]++;
                confidence[b] += c;
                if (made.right()[k]) {
                    right[b]++;
                }
            }
        }

        double meanConfidence(int b) {
            return confidence[b] / count[b];
        }

        double accuracy(int b) {
            return (double) right[b] / count[b];
        }

        /** The gap between confidence and accuracy in each bin, weighted by the share of predictions in it. */
        double expectedCalibrationError() {
            double sum = 0.0;
            for (int b = 0; b < count.length; b++) {
                if (count[b] > 0) {
                    double gap = accuracy(b) - meanConfidence(b);
                    sum += count[b] * (gap >= 0.0 ? gap : -gap);
                }
            }
            return sum / total;
        }
    }

    /** A share between 0 and 1 as a whole percentage. */
    static int percent(double x) {
        return (int) (x * 100.0 + 0.5);
    }

    /** Fill the table and draw one point per bin on the reliability diagram, joined by a line. */
    private static List<Integer> show(Bins bins, TracedGrid table, TracedPlane diagram, String name, String state) {
        List<Integer> points = new ArrayList<>();
        List<double[]> line = new ArrayList<>();
        for (int b = 0; b < bins.count.length; b++) {
            table.set(b, 0, bins.count[b]);
            if (bins.count[b] == 0) {
                for (int column = 1; column < 4; column++) {
                    table.setText(b, column, "-");
                }
                continue;
            }
            double confidence = bins.meanConfidence(b);
            double accuracy = bins.accuracy(b);
            table.set(b, 1, percent(confidence));
            table.set(b, 2, percent(accuracy));
            table.set(b, 3, percent(accuracy) - percent(confidence));
            points.add(diagram.add(confidence, accuracy, null, "diamond"));
            line.add(new double[] {confidence, accuracy});
        }
        diagram.path(name, line, false, state);
        return points;
    }

    /**
     * Scan a grid of temperatures for the lowest loss, then close in on the minimum by golden-section search.
     * The loss is convex in 1 / T, so it has a single valley in T and narrowing a bracket around it is safe.
     */
    static double fitTemperature(Predictions made, double low, double high, int steps, TracedPlot chart) {
        double width = (high - low) / (steps - 1);
        double best = low;
        double bestLoss = 0.0;
        for (int k = 0; k < steps; k++) {
            double temperature = low + width * k;
            double loss = negativeLogLikelihood(made, temperature);
            chart.add("loss", temperature, loss);
            if (k == 0 || loss < bestLoss) {
                best = temperature;
                bestLoss = loss;
            }
        }
        double a = Math.max(low, best - width);
        double b = Math.min(high, best + width);
        double left = b - GOLDEN * (b - a);
        double right = a + GOLDEN * (b - a);
        double leftLoss = negativeLogLikelihood(made, left);
        double rightLoss = negativeLogLikelihood(made, right);
        while (b - a > 1e-4) {
            if (leftLoss < rightLoss) {
                b = right;
                right = left;
                rightLoss = leftLoss;
                left = b - GOLDEN * (b - a);
                leftLoss = negativeLogLikelihood(made, left);
            } else {
                a = left;
                left = right;
                leftLoss = rightLoss;
                right = a + GOLDEN * (b - a);
                rightLoss = negativeLogLikelihood(made, right);
            }
        }
        return (a + b) / 2.0;
    }

    public static void run(Json input, Tracer t) {
        Prng prng = new Prng(input.get("seed").asLong());
        Predictions made = makePredictions(prng, input.get("count").asInt(), input.get("max_margin").asDouble(),
                input.get("rule"));
        int count = input.get("bins").asInt();
        List<String> labels = new ArrayList<>();
        for (int b = 0; b < count; b++) {
            labels.add((50 + 50 * b / count) + "-" + (50 + 50 * (b + 1) / count) + "%");
        }
        t.legend("target", "Before scaling");
        t.legend("done", "After scaling");

        TracedPlane diagram = t.plane("reliability", input.get("plane"));
        diagram.path("perfect calibration", List.of(new double[] {0.5, 0.5}, new double[] {1.0, 1.0}), false, null);
        TracedGrid table = t.table("bins", labels, List.of("count", "confidence %", "accuracy %", "gap"));
        Bins before = new Bins(made, 1.0, count);
        List<Integer> points = show(before, table, diagram, "before", "target");
        double errorBefore = before.expectedCalibrationError();
        t.set("ECE before", errorBefore);
        t.set("loss before", negativeLogLikelihood(made, 1.0));

        TracedPlot chart = t.plot("loss", List.of("loss"), "temperature", "negative log-likelihood");
        Json search = input.get("search");
        double temperature = fitTemperature(made, search.get("low").asDouble(), search.get("high").asDouble(),
                search.get("steps").asInt(), chart);
        t.set("temperature", temperature);
        t.set("loss after", negativeLogLikelihood(made, temperature));
        if (temperature > 0.95 && temperature < 1.05) {
            t.note("The best temperature is almost exactly 1: dividing by it changes almost nothing");
        } else if (temperature > 1.0) {
            t.note("The best temperature is above 1: dividing by it pulls every confidence towards 50%");
        } else {
            t.note("The best temperature is below 1: dividing by it pushes every confidence away from 50%");
        }

        diagram.removeAll(points);
        Bins after = new Bins(made, temperature, count);
        show(after, table, diagram, "after", "done");
        double errorAfter = after.expectedCalibrationError();
        t.set("ECE after", errorAfter);
        if (errorBefore < 0.03) {
            t.note("The classifier was already calibrated: every bin was within a few points of the diagonal, and still is");
        } else if (errorAfter < errorBefore / 2.0) {
            t.note("One number was enough: the bins now lie along the diagonal, and no prediction changed its answer");
        } else {
            t.note("One temperature cannot fix this: it moves every confidence the same way, and the errors here point both ways");
        }
    }
}
