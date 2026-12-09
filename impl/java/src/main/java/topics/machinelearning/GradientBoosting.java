// Gradient boosting: fit a one-split tree to what the model still gets wrong, add a fraction of it, and repeat.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.TreeSet;

public final class GradientBoosting {
    private GradientBoosting() {}

    /** A regression tree with one split: {@code left} for x below the threshold, {@code right} from it on. */
    public record Stump(double threshold, double left, double right) {
        double predict(double x) {
            return x < threshold ? left : right;
        }
    }

    /** What boosting returns: the starting constant and the stumps, in the order they were added. */
    public record Model(double base, List<Stump> stumps) {}

    /**
     * The stump with the smallest squared error on the targets. Null if every x is the same.
     *
     * <p>Each side predicts the mean of its targets. A threshold is tried halfway between each two
     * neighbouring x values; of equally good ones the first wins.
     */
    public static Stump fitStump(List<Double> xs, List<Double> targets) {
        List<Double> values = new ArrayList<>(new TreeSet<>(xs));
        Stump best = null;
        double bestError = 0.0;
        for (int k = 0; k + 1 < values.size(); k++) {
            double threshold = (values.get(k) + values.get(k + 1)) / 2.0;
            double leftSum = 0.0;
            int leftCount = 0;
            double rightSum = 0.0;
            int rightCount = 0;
            for (int i = 0; i < xs.size(); i++) {
                if (xs.get(i) < threshold) {
                    leftSum += targets.get(i);
                    leftCount++;
                } else {
                    rightSum += targets.get(i);
                    rightCount++;
                }
            }
            Stump stump = new Stump(threshold, leftSum / leftCount, rightSum / rightCount);
            double error = 0.0;
            for (int i = 0; i < xs.size(); i++) {
                double miss = targets.get(i) - stump.predict(xs.get(i));
                error += miss * miss;
            }
            if (best == null || error < bestError) {
                best = stump;
                bestError = error;
            }
        }
        return best;
    }

    /** What the boosted model predicts at x: the starting constant plus a fraction of every stump, in order. */
    public static double modelValue(double base, double rate, List<Stump> stumps, double x) {
        double value = base;
        for (Stump stump : stumps) {
            value += rate * stump.predict(x);
        }
        return value;
    }

    /** The model as a staircase across the plane: flat between thresholds, a step at each one. */
    private static List<double[]> modelLine(TracedPlane plane, double base, double rate, List<Stump> stumps) {
        TreeSet<Double> thresholds = new TreeSet<>();
        for (Stump stump : stumps) {
            thresholds.add(stump.threshold());
        }
        List<double[]> line = new ArrayList<>();
        double start = plane.xMin();
        for (double threshold : thresholds) {
            double step = modelValue(base, rate, stumps, start);
            line.add(new double[] {start, step});
            line.add(new double[] {threshold, step});
            start = threshold;
        }
        double value = modelValue(base, rate, stumps, start);
        line.add(new double[] {start, value});
        line.add(new double[] {plane.xMax(), value});
        return line;
    }

    private static List<double[]> stumpLine(TracedPlane plane, Stump stump) {
        return List.of(
                new double[] {plane.xMin(), stump.left()}, new double[] {stump.threshold(), stump.left()},
                new double[] {stump.threshold(), stump.right()}, new double[] {plane.xMax(), stump.right()});
    }

    private static double meanSquaredError(List<Double> residuals) {
        double total = 0.0;
        for (double r : residuals) {
            total += r * r;
        }
        return total / residuals.size();
    }

    /** Boost stumps for squared error. Return the starting constant and the stumps. */
    public static Model gradientBoosting(TracedPlane data, TracedPlane errors, TracedPlot chart, Tracer t,
            List<Double> xs, List<Double> ys, double rate, int rounds) {
        // Start from the best constant: the mean.
        double base = 0.0;
        for (double y : ys) {
            base += y;
        }
        base /= ys.size();
        List<Stump> stumps = new ArrayList<>();
        data.path("model", modelLine(data, base, rate, stumps), false, "path");

        // For squared error the negative gradient is the residual: what is still left to explain.
        List<Double> predictions = new ArrayList<>();
        List<Double> residuals = new ArrayList<>();
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < xs.size(); i++) {
            predictions.add(base);
            residuals.add(ys.get(i) - base);
            points.add(errors.add(xs.get(i), residuals.get(i)));
        }
        chart.add("error", 0, meanSquaredError(residuals));

        for (int round = 1; round <= rounds; round++) {
            t.set("round", round);
            Stump stump = fitStump(xs, residuals);
            if (stump == null) {
                t.note("Every point has the same x, so no stump can split them: the mean is already the best model");
                break;
            }
            errors.path("stump", stumpLine(errors, stump), false, "active");
            t.set("threshold", stump.threshold());
            stumps.add(stump);
            // Add a fraction of the stump to the model; every residual shrinks by that much of the stump.
            for (int i = 0; i < xs.size(); i++) {
                predictions.set(i, predictions.get(i) + rate * stump.predict(xs.get(i)));
                residuals.set(i, ys.get(i) - predictions.get(i));
                errors.move(points.get(i), xs.get(i), residuals.get(i));
            }
            data.path("model", modelLine(data, base, rate, stumps), false, "path");
            chart.add("error", round, meanSquaredError(residuals));
        }
        return new Model(base, stumps);
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Model");
        t.legend("active", "Stump");
        TracedPlane data = t.plane("data", input.get("plane"));
        List<Double> xs = new ArrayList<>();
        List<Double> ys = new ArrayList<>();
        for (Json point : input.get("points").asList()) {
            data.add(point.get(0).asDouble(), point.get(1).asDouble());
            xs.add(point.get(0).asDouble());
            ys.add(point.get(1).asDouble());
        }
        TracedPlane errors = t.plane("residuals", input.get("residual_plane"));
        TracedPlot chart = t.plot("error", List.of("error"), "round", "mean squared error");
        double rate = input.get("learning_rate").asDouble();
        t.set("learning rate", rate);
        gradientBoosting(data, errors, chart, t, xs, ys, rate, input.get("rounds").asInt());
    }
}
