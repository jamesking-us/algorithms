// AdaBoost: train one-question classifiers in turn, each on the points the ones before it got wrong, and let them vote.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.TreeSet;

public final class Adaboost {
    private Adaboost() {}

    private static final String[] AXES = {"x", "y"};

    /** Predicts {@code sign} (+1 or -1) where the coordinate on {@code axis} is below the threshold, and the opposite elsewhere. */
    public record Stump(int axis, double threshold, int sign) {
        int predict(double x, double y) {
            double value = axis == 0 ? x : y;
            return value < threshold ? sign : -sign;
        }
    }

    /** The best stump and its weighted error. */
    public record Choice(Stump stump, double error) {}

    /** The stumps and their votes. */
    public record Ensemble(List<Stump> stumps, List<Double> alphas) {}

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    public static String decimal(double value) {
        long hundredths = (long) Math.floor(Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /** The stump as a rule, such as "x &lt; 3.5 is +". */
    private static String describe(Stump stump) {
        return AXES[stump.axis()] + " < " + decimal(stump.threshold()) + " is " + (stump.sign() > 0 ? "+" : "-");
    }

    /**
     * The stump with the smallest weighted error, and that error. A null stump if every point is in the same place.
     *
     * <p>Thresholds lie halfway between neighbouring values on each axis; each is tried both ways
     * round. Of equally good stumps the first one tried wins.
     */
    public static Choice bestStump(List<Double> xs, List<Double> ys, List<Integer> labels, double[] weights) {
        Stump best = null;
        double bestError = 0.0;
        for (int axis = 0; axis < 2; axis++) {
            List<Double> values = new ArrayList<>(new TreeSet<>(axis == 0 ? xs : ys));
            for (int k = 0; k + 1 < values.size(); k++) {
                double threshold = (values.get(k) + values.get(k + 1)) / 2.0;
                for (int sign : new int[] {1, -1}) {
                    Stump stump = new Stump(axis, threshold, sign);
                    double error = 0.0;
                    for (int i = 0; i < xs.size(); i++) {
                        if (stump.predict(xs.get(i), ys.get(i)) != labels.get(i)) {
                            error += weights[i];
                        }
                    }
                    if (best == null || error < bestError) {
                        best = stump;
                        bestError = error;
                    }
                }
            }
        }
        return new Choice(best, bestError);
    }

    /** The weighted vote at a position: positive means class +, negative class -. */
    public static double score(List<Stump> stumps, List<Double> alphas, double x, double y) {
        double total = 0.0;
        for (int k = 0; k < stumps.size(); k++) {
            total += alphas.get(k) * stumps.get(k).predict(x, y);
        }
        return total;
    }

    private static List<double[]> boundary(TracedPlane plane, Stump stump) {
        if (stump.axis() == 0) {
            return List.of(new double[] {stump.threshold(), plane.yMin()}, new double[] {stump.threshold(), plane.yMax()});
        }
        return List.of(new double[] {plane.xMin(), stump.threshold()}, new double[] {plane.xMax(), stump.threshold()});
    }

    /** Boost stumps for up to {@code rounds} rounds. Return the stumps and their votes. */
    public static Ensemble adaboost(TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t, List<Integer> points,
            List<Integer> labels, int rounds) {
        int n = points.size();
        List<Double> xs = new ArrayList<>();
        List<Double> ys = new ArrayList<>();
        for (int p : points) {
            xs.add(plane.x(p));
            ys.add(plane.y(p));
        }
        double[] weights = new double[n];
        Arrays.fill(weights, 1.0 / n);
        for (int i = 0; i < n; i++) {
            table.setReal(0, i, weights[i]);
        }
        List<Stump> stumps = new ArrayList<>();
        List<Double> alphas = new ArrayList<>();
        for (int round = 1; round <= rounds; round++) {
            t.set("round", round);
            Choice choice = bestStump(xs, ys, labels, weights);
            if (choice.stump() == null) {
                t.note("Every point is in the same place, so no stump can split them");
                break;
            }
            Stump stump = choice.stump();
            double error = choice.error();
            t.set("weighted error", error);
            if (error >= 0.5) {
                t.note("No stump does better than a coin toss on these weights, so boosting stops");
                break;
            }
            // The stump's say in the vote: large when its weighted error is small.
            double alpha = 0.5 * Fmath.log((1.0 - error) / Math.max(error, 1e-10));
            t.set("alpha", alpha);
            stumps.add(stump);
            alphas.add(alpha);
            plane.path("round " + round + ": " + describe(stump), boundary(plane, stump), false, null);

            // Reweight: mistakes are multiplied by e^alpha, hits by e^-alpha, then all are scaled to sum to one.
            List<Integer> wrong = new ArrayList<>();
            List<Integer> right = new ArrayList<>();
            double total = 0.0;
            for (int i = 0; i < n; i++) {
                int vote = stump.predict(xs.get(i), ys.get(i));
                if (vote != labels.get(i)) {
                    wrong.add(points.get(i));
                } else {
                    right.add(points.get(i));
                }
                weights[i] *= Fmath.exp(-alpha * labels.get(i) * vote);
                total += weights[i];
            }
            for (int i = 0; i < n; i++) {
                weights[i] /= total;
                table.setReal(0, i, weights[i]);
            }
            plane.markAll(right, "idle");
            plane.markAll(wrong, "target");

            plane.setField(21, 21, (x, y) -> score(stumps, alphas, x, y), false);
            int mistakes = 0;
            for (int i = 0; i < n; i++) {
                if ((score(stumps, alphas, xs.get(i), ys.get(i)) > 0.0 ? 1 : -1) != labels.get(i)) {
                    mistakes++;
                }
            }
            chart.add("weighted error", round, error);
            chart.add("vote's error", round, (double) mistakes / n);
            if (error == 0.0) {
                t.note("This stump alone classifies every point correctly, so there is nothing left to boost");
                break;
            }
        }
        return new Ensemble(stumps, alphas);
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Misclassified");
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        List<Integer> labels = new ArrayList<>();
        List<String> names = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            int label = item.get(2).asInt();
            int point = plane.add(item.get(0).asDouble(), item.get(1).asDouble(), Integer.toString(points.size() + 1), "dot");
            plane.group(point, label);
            points.add(point);
            labels.add(label == 1 ? 1 : -1);
            names.add(Integer.toString(points.size()));
        }
        TracedGrid table = t.table("weights", List.of("weight"), names);
        TracedPlot chart = t.plot("error", List.of("weighted error", "vote's error"), "round", "error");
        Ensemble ensemble = adaboost(plane, table, chart, t, points, labels, input.get("rounds").asInt());

        // The final classifier is the weighted vote; show which points it still gets wrong.
        List<Integer> wrong = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            double vote = score(ensemble.stumps(), ensemble.alphas(), plane.x(points.get(i)), plane.y(points.get(i)));
            if ((vote > 0.0 ? 1 : -1) != labels.get(i)) {
                wrong.add(points.get(i));
            }
        }
        plane.markAll(points, "idle");
        plane.markAll(wrong, "target");
        t.set("vote's mistakes", wrong.size());
    }
}
