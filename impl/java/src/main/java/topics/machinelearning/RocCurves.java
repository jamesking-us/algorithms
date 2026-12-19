// ROC curves, AUC and precision-recall: how good is a classifier's score at putting positives above negatives?
//
// Every example has a score and a true class. A threshold turns scores into answers: at or above it, "positive".
// Lowering the threshold from the top score to the bottom one lets the examples in one at a time, and each step
// moves the true positive rate (the share of positives let in) or the false positive rate (the share of negatives
// let in). The ROC curve plots one against the other; the area under it (AUC) is computed by the trapezoid rule and
// checked against its other meaning: the share of positive-negative pairs that the scores put in the right order.
package topics.machinelearning;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class RocCurves {
    private RocCurves() {}

    /** Scores from 0 to 100, scattered around a mean, rounded to a multiple of `step`. A stand-in classifier. */
    static List<Integer> makeScores(Prng prng, int count, double mean, double spread, int step) {
        List<Integer> scores = new ArrayList<>();
        for (int n = 0; n < count; n++) {
            double value = mean + spread * prng.nextGaussian();
            value = value < 0.0 ? 0.0 : (value > 100.0 ? 100.0 : value);
            int whole = (int) (value + 0.5);
            scores.add((whole + step / 2) / step * step);
        }
        return scores;
    }

    /** The examples from the highest score to the lowest; on a tie positives first, then by number. */
    static List<Integer> ranked(List<Integer> scores, List<Boolean> positive) {
        List<Integer> order = new ArrayList<>();
        for (int k = 0; k < scores.size(); k++) {
            order.add(k);
        }
        order.sort((a, b) -> {
            if (!scores.get(a).equals(scores.get(b))) {
                return Integer.compare(scores.get(b), scores.get(a));
            }
            if (!positive.get(a).equals(positive.get(b))) {
                return positive.get(a) ? -1 : 1;
            }
            return Integer.compare(a, b);
        });
        return order;
    }

    /**
     * The other meaning of AUC: the share of (positive, negative) pairs where the positive scores higher, a tie
     * counting one half. Every pair is compared.
     */
    static double pairAuc(List<Integer> scores, List<Boolean> positive) {
        long halves = 0;
        long pairs = 0;
        for (int p = 0; p < scores.size(); p++) {
            if (!positive.get(p)) {
                continue;
            }
            for (int n = 0; n < scores.size(); n++) {
                if (positive.get(n)) {
                    continue;
                }
                pairs++;
                int high = scores.get(p);
                int low = scores.get(n);
                if (high > low) {
                    halves += 2;
                } else if (high == low) {
                    halves += 1;
                }
            }
        }
        return halves / (2.0 * pairs);
    }

    public static void run(Json input, Tracer t) {
        Prng prng = new Prng(input.get("seed").asLong());
        int step = input.get("step").asInt();
        int totalPositive = input.get("positives").asInt();
        int totalNegative = input.get("negatives").asInt();
        double spread = input.get("spread").asDouble();
        List<Integer> scores = makeScores(prng, totalPositive, input.get("positive_mean").asDouble(), spread, step);
        scores.addAll(makeScores(prng, totalNegative, input.get("negative_mean").asDouble(), spread, step));
        List<Boolean> positive = new ArrayList<>();
        for (int k = 0; k < scores.size(); k++) {
            positive.add(k < totalPositive);
        }
        t.legend("done", "True positive (let in)");
        t.legend("rejected", "False positive (let in)");

        List<Integer> order = ranked(scores, positive);
        int[] values = new int[order.size()];
        List<String> labels = new ArrayList<>();
        for (int i = 0; i < order.size(); i++) {
            values[i] = scores.get(order.get(i));
            labels.add(positive.get(order.get(i)) ? "+" : "-");
        }
        TracedArray bars = t.labelledArray("scores", values, labels);
        TracedPlane roc = t.plane("ROC curve", input.get("plane"));
        roc.path("chance", List.of(new double[] {0.0, 0.0}, new double[] {1.0, 1.0}), false, "visited");
        roc.path("ROC", List.of(new double[] {0.0, 0.0}), false, "path");
        List<double[]> curve = new ArrayList<>();
        curve.add(new double[] {0.0, 0.0});
        TracedPlot chart = t.plot("precision-recall", List.of("precision"), "recall", "precision",
                new PlotOptions().yRange(0, 1));
        chart.reference("share of positives", (double) totalPositive / (totalPositive + totalNegative));

        int truePositives = 0;
        int falsePositives = 0;
        double area = 0.0;
        int i = 0;
        while (i < order.size()) {
            int threshold = scores.get(order.get(i));
            t.set("threshold", threshold);
            // Everything scoring at least the threshold is let in together: tied examples move as one.
            while (i < order.size() && scores.get(order.get(i)) == threshold) {
                if (positive.get(order.get(i))) {
                    truePositives++;
                    bars.mark(i, "done");
                } else {
                    falsePositives++;
                    bars.mark(i, "rejected");
                }
                i++;
            }
            bars.pointer("threshold", i - 1);
            t.set("true positives", truePositives);
            t.set("false positives", falsePositives);
            double x = (double) falsePositives / totalNegative;
            double y = (double) truePositives / totalPositive;
            double[] previous = curve.get(curve.size() - 1);
            area += (x - previous[0]) * (y + previous[1]) / 2.0;
            curve.add(new double[] {x, y});
            roc.extend("ROC", x, y);
            chart.add("precision", (double) truePositives / totalPositive,
                    (double) truePositives / (truePositives + falsePositives));
        }

        List<double[]> region = new ArrayList<>(curve);
        region.add(new double[] {1.0, 0.0});
        roc.path("area", region, true, "path", true);
        t.set("AUC by trapezoids", area);
        t.set("AUC by pairs", pairAuc(scores, positive));
        t.note("The area under the curve is the share of positive-negative pairs the scores put in order, a tie counting half: "
                + (totalPositive * totalNegative) + " pairs, the same number both ways");
        if (totalNegative >= 4 * totalPositive) {
            t.note("With " + totalNegative + " negatives to " + totalPositive
                    + " positives a small false positive rate is still many false positives: the ROC curve looks good"
                    + " while precision falls towards the share of positives");
        } else if (area < 0.6) {
            t.note("The curve hugs the diagonal: the scores barely separate the classes, and the area is near one half");
        }
    }
}
