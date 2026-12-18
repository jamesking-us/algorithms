// Bayesian optimization: look for the highest point of a function that is expensive to evaluate. Fit a
// Gaussian process to the points tried so far, which gives a mean and an uncertainty everywhere; evaluate
// next where mean plus a multiple of the uncertainty is highest; repeat.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class BayesianOptimization {
    private BayesianOptimization() {}

    /**
     * Newton's method, written out so that every language computes the same digits: start above the root
     * and step down until the steps stop getting smaller.
     */
    public static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double root = x > 1.0 ? x : 1.0;
        while (true) {
            double closer = 0.5 * (root + x / root);
            if (closer >= root) {
                return root;
            }
            root = closer;
        }
    }

    /** The function being optimised: a sum of bell-shaped bumps, each given as centre, width and height. */
    public static double objective(double[][] bumps, double x) {
        double total = 0.0;
        for (double[] bump : bumps) {
            double z = (x - bump[0]) / bump[1];
            total += bump[2] * Fmath.exp(-z * z);
        }
        return total;
    }

    /**
     * How strongly the values at two points are expected to agree: signal^2 when they coincide, falling
     * off with distance on the scale of `length`.
     */
    public static double kernel(double a, double b, double length, double signal) {
        double d = (a - b) / length;
        return signal * signal * Fmath.exp(-0.5 * d * d);
    }

    /** The lower triangle L with L times its transpose equal to a symmetric positive definite matrix. */
    public static double[][] cholesky(double[][] matrix) {
        int n = matrix.length;
        double[][] lower = new double[n][n];
        for (int i = 0; i < n; i++) {
            for (int j = 0; j <= i; j++) {
                double total = matrix[i][j];
                for (int k = 0; k < j; k++) {
                    total -= lower[i][k] * lower[j][k];
                }
                if (i == j) {
                    lower[i][j] = squareRoot(total);
                } else {
                    lower[i][j] = total / lower[j][j];
                }
            }
        }
        return lower;
    }

    /** Solve L y = b from the top row down. */
    public static double[] solveLower(double[][] lower, double[] b) {
        double[] y = new double[b.length];
        for (int i = 0; i < b.length; i++) {
            double total = b[i];
            for (int k = 0; k < i; k++) {
                total -= lower[i][k] * y[k];
            }
            y[i] = total / lower[i][i];
        }
        return y;
    }

    /** Solve L^T x = y from the bottom row up. */
    public static double[] solveUpper(double[][] lower, double[] y) {
        int n = y.length;
        double[] x = new double[n];
        for (int i = n - 1; i >= 0; i--) {
            double total = y[i];
            for (int k = i + 1; k < n; k++) {
                total -= lower[k][i] * x[k];
            }
            x[i] = total / lower[i][i];
        }
        return x;
    }

    /** The mean and the standard deviation of the value at a point. */
    public record Prediction(double mean, double deviation) {}

    /**
     * A Gaussian process fitted to the evaluations so far: a cheap stand-in for the expensive function
     * that says, for any x, what the value probably is and how unsure that guess is.
     */
    public static final class Surrogate {
        private final double[] xs;
        private final double length;
        private final double signal;
        private final double[][] lower;
        private final double[] weights;

        public Surrogate(double[] xs, double[] ys, double length, double signal, double jitter) {
            this.xs = xs.clone();
            this.length = length;
            this.signal = signal;
            int n = xs.length;
            double[][] matrix = new double[n][n];
            for (int i = 0; i < n; i++) {
                for (int j = 0; j < n; j++) {
                    matrix[i][j] = kernel(xs[i], xs[j], length, signal);
                }
            }
            for (int i = 0; i < n; i++) {
                matrix[i][i] += jitter; // keeps the matrix safely positive definite
            }
            lower = cholesky(matrix);
            weights = solveUpper(lower, solveLower(lower, ys)); // K^-1 y
        }

        /** The mean and the standard deviation of the value at x, given the evaluations. */
        public Prediction predict(double x) {
            double[] near = new double[xs.length];
            for (int i = 0; i < near.length; i++) {
                near[i] = kernel(x, xs[i], length, signal);
            }
            double mean = 0.0;
            for (int i = 0; i < near.length; i++) {
                mean += near[i] * weights[i];
            }
            double[] v = solveLower(lower, near);
            double variance = signal * signal;
            for (double value : v) {
                variance -= value * value;
            }
            return new Prediction(mean, squareRoot(variance));
        }
    }

    /** A number to two decimal places. */
    private static String twoPlaces(double value) {
        int hundredths = value >= 0.0 ? (int) (value * 100.0 + 0.5) : (int) (-value * 100.0 + 0.5);
        String sign = value < 0.0 && hundredths > 0 ? "-" : "";
        return sign + hundredths / 100 + "." + hundredths / 10 % 10 + hundredths % 10;
    }

    /** The evaluations paid for so far, and the best of them. */
    private static final class Search {
        private final double[][] bumps;
        private final double[] candidates;
        private final TracedPlane plane;
        private final Tracer t;
        private final TracedPlot chart;
        final boolean[] tried;
        final double[] xs; // the first `count` entries are in use
        final double[] ys;
        int count;
        private int bestPoint = -1;
        double bestX;
        double bestY;

        Search(double[][] bumps, double[] candidates, TracedPlane plane, Tracer t) {
            this.bumps = bumps;
            this.candidates = candidates;
            this.plane = plane;
            this.t = t;
            chart = t.plot("progress", List.of("best value found"), "evaluations", "value");
            tried = new boolean[candidates.length];
            xs = new double[candidates.length];
            ys = new double[candidates.length];
        }

        /** Pay for one evaluation of the function, at candidate k. */
        void evaluate(int k) {
            double value = objective(bumps, candidates[k]);
            tried[k] = true;
            xs[count] = candidates[k];
            ys[count] = value;
            count++;
            int point = plane.add(candidates[k], value);
            plane.probe(point);
            plane.mark(point, "done");
            if (bestPoint == -1 || value > bestY) {
                if (bestPoint != -1) {
                    plane.mark(bestPoint, "done");
                }
                plane.mark(point, "target");
                bestPoint = point;
                bestX = candidates[k];
                bestY = value;
            }
            t.set("evaluations", count);
            chart.add("best value found", count, bestY);
        }
    }

    /** The best x found, its value and the number of evaluations made. */
    public record Found(double x, double y, int evaluations) {}

    /**
     * Evaluate the candidates in `startAt`, then choose each next one by the upper confidence bound, up to
     * `evaluations` in all. Candidates are `grid` evenly spaced values of x across the plane.
     */
    public static Found optimize(double[][] bumps, int[] startAt, int grid, int evaluations, double length,
            double signal, double jitter, double exploration, TracedPlane plane, Tracer t) {
        double[] candidates = new double[grid];
        List<double[]> hidden = new ArrayList<>();
        for (int k = 0; k < grid; k++) {
            candidates[k] = plane.xMin() + (plane.xMax() - plane.xMin()) * k / (grid - 1);
            hidden.add(new double[] {candidates[k], objective(bumps, candidates[k])});
        }
        plane.path("hidden function", hidden, false, "rejected");
        Search search = new Search(bumps, candidates, plane, t);
        for (int k : startAt) {
            search.evaluate(k);
        }
        while (search.count < evaluations && search.count < grid) {
            Surrogate surrogate = new Surrogate(Arrays.copyOf(search.xs, search.count),
                    Arrays.copyOf(search.ys, search.count), length, signal, jitter);
            List<double[]> meanLine = new ArrayList<>();
            List<double[]> upperLine = new ArrayList<>();
            List<double[]> lowerLine = new ArrayList<>();
            int choice = -1;
            double choiceBound = 0.0;
            for (int k = 0; k < grid; k++) {
                Prediction at = surrogate.predict(candidates[k]);
                double bound = at.mean() + exploration * at.deviation();
                meanLine.add(new double[] {candidates[k], at.mean()});
                upperLine.add(new double[] {candidates[k], bound});
                lowerLine.add(new double[] {candidates[k], at.mean() - exploration * at.deviation()});
                if (!search.tried[k] && (choice == -1 || bound > choiceBound)) {
                    choice = k;
                    choiceBound = bound;
                }
            }
            plane.path("mean", meanLine, false, "path");
            plane.path("upper bound", upperLine, false, "visited");
            plane.path("lower bound", lowerLine, false, "visited");
            search.evaluate(choice);
        }
        return new Found(search.bestX, search.bestY, search.count);
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Hidden function");
        t.legend("path", "Surrogate mean");
        t.legend("visited", "Mean plus and minus the weighted uncertainty");
        t.legend("done", "Evaluated");
        t.legend("target", "Best so far");
        TracedPlane plane = t.plane("search", input.get("plane"));
        List<Json> given = input.get("bumps").asList();
        double[][] bumps = new double[given.size()][3];
        for (int b = 0; b < bumps.length; b++) {
            for (int part = 0; part < 3; part++) {
                bumps[b][part] = given.get(b).get(part).asDouble();
            }
        }
        int grid = input.get("grid").asInt();
        Found found = optimize(bumps, input.get("start_at").asIntArray(), grid, input.get("evaluations").asInt(),
                input.get("length").asDouble(), input.get("signal").asDouble(), input.get("jitter").asDouble(),
                input.get("exploration").asDouble(), plane, t);
        // For the note only: the true best candidate, by evaluating all of them, which the search cannot afford.
        double topX = plane.xMin();
        double topY = objective(bumps, topX);
        for (int k = 1; k < grid; k++) {
            double x = plane.xMin() + (plane.xMax() - plane.xMin()) * k / (grid - 1);
            if (objective(bumps, x) > topY) {
                topX = x;
                topY = objective(bumps, x);
            }
        }
        t.note("Best found in " + found.evaluations() + " evaluations: f(" + twoPlaces(found.x()) + ") = "
                + twoPlaces(found.y()) + ". The highest of all " + grid + " candidates is f(" + twoPlaces(topX)
                + ") = " + twoPlaces(topY));
    }
}
