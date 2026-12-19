// Double descent: test error falls, peaks where the model can just fit the training points, then falls again.
//
// Noisy samples of a curve are fitted with the first p Legendre polynomials, for growing p. Each fit is the
// least-squares solution of smallest norm: with fewer features than points that is ordinary least squares,
// with more it is the interpolating fit with the smallest weights. It is found by solving the regularised
// normal equations with a ridge term so small that it only decides between the interpolating fits.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class DoubleDescent {
    private DoubleDescent() {}

    /** The curve the data are noisy samples of. */
    static double target(double x) {
        return Fmath.sin(3.0 * x);
    }

    /** The first `count` Legendre polynomials at x, by their three-term recurrence. */
    static double[] legendre(double x, int count) {
        double[] values = new double[Math.max(count, 2)];
        values[0] = 1.0;
        values[1] = x;
        for (int k = 1; k < count - 1; k++) {
            values[k + 1] = ((2 * k + 1) * x * values[k] - k * values[k - 1]) / (k + 1);
        }
        return count >= 2 ? values : new double[] {1.0};
    }

    /** Solve a·x = b by Gaussian elimination with partial pivoting. `a` and `b` are overwritten. */
    static double[] solve(double[][] a, double[] b) {
        int n = b.length;
        for (int column = 0; column < n; column++) {
            int pivot = column;
            for (int row = column + 1; row < n; row++) {
                if (Math.abs(a[row][column]) > Math.abs(a[pivot][column])) {
                    pivot = row;
                }
            }
            double[] heldRow = a[column];
            a[column] = a[pivot];
            a[pivot] = heldRow;
            double held = b[column];
            b[column] = b[pivot];
            b[pivot] = held;
            for (int row = column + 1; row < n; row++) {
                double factor = a[row][column] / a[column][column];
                for (int k = column; k < n; k++) {
                    a[row][k] -= factor * a[column][k];
                }
                b[row] -= factor * b[column];
            }
        }
        double[] x = new double[n];
        for (int row = n - 1; row >= 0; row--) {
            double total = b[row];
            for (int k = row + 1; k < n; k++) {
                total -= a[row][k] * x[k];
            }
            x[row] = total / a[row][row];
        }
        return x;
    }

    /**
     * The weights w minimising |features·w - ys|² + ridge·|w|².
     *
     * <p>As the ridge goes to zero this is the least-squares fit of smallest norm. With no more features than
     * points, solve the p by p system (FᵀF + ridge·I)·w = Fᵀy. With more, solve the n by n system
     * (F·Fᵀ + ridge·I)·a = y and take w = Fᵀa: the same w, from a smaller and better-behaved system.
     */
    static double[] fit(double[][] features, double[] ys, double ridge) {
        int n = ys.length;
        int p = features[0].length;
        if (p <= n) {
            double[][] gram = new double[p][p];
            double[] right = new double[p];
            for (int i = 0; i < p; i++) {
                for (int j = 0; j < p; j++) {
                    double total = 0.0;
                    for (int k = 0; k < n; k++) {
                        total += features[k][i] * features[k][j];
                    }
                    gram[i][j] = total;
                }
                gram[i][i] += ridge;
                double total = 0.0;
                for (int k = 0; k < n; k++) {
                    total += features[k][i] * ys[k];
                }
                right[i] = total;
            }
            return solve(gram, right);
        }
        double[][] gram = new double[n][n];
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                double total = 0.0;
                for (int k = 0; k < p; k++) {
                    total += features[i][k] * features[j][k];
                }
                gram[i][j] = total;
            }
            gram[i][i] += ridge;
        }
        double[] a = solve(gram, ys.clone());
        double[] weights = new double[p];
        for (int k = 0; k < p; k++) {
            double total = 0.0;
            for (int i = 0; i < n; i++) {
                total += features[i][k] * a[i];
            }
            weights[k] = total;
        }
        return weights;
    }

    static double predict(double[] weights, double x) {
        double[] basis = legendre(x, weights.length);
        double total = 0.0;
        for (int k = 0; k < weights.length; k++) {
            total += weights[k] * basis[k];
        }
        return total;
    }

    static double meanSquaredError(double[] weights, double[] xs, double[] ys) {
        double total = 0.0;
        for (int k = 0; k < xs.length; k++) {
            double gap = predict(weights, xs[k]) - ys[k];
            total += gap * gap;
        }
        return total / xs.length;
    }

    /** An error in thousandths, to the nearest whole one: small errors would otherwise print with an exponent. */
    private static long thousandths(double x) {
        return (long) (x * 1000.0 + 0.5);
    }

    private static double clamp(double value, double low, double high) {
        return value < low ? low : value > high ? high : value;
    }

    public static void run(Json input, Tracer t) {
        int count = input.get("points").asInt();
        double noise = input.get("noise").asDouble();
        double ridge = input.get("ridge").asDouble();
        int[] sizes = input.get("sizes").asIntArray();
        Prng prng = new Prng(input.get("seed").asLong());
        // Training points evenly spaced, each a sample of the curve plus noise.
        double[] xs = new double[count];
        double[] ys = new double[count];
        for (int k = 0; k < count; k++) {
            double x = count > 1 ? -0.95 + 1.9 * k / (count - 1) : 0.0;
            double bump = prng.nextGaussian();
            xs[k] = x;
            ys[k] = target(x) + noise * bump;
        }
        // Test points: the curve itself, on a fine grid.
        int grid = input.get("grid").asInt();
        double[] testXs = new double[grid];
        double[] testYs = new double[grid];
        for (int k = 0; k < grid; k++) {
            testXs[k] = -1.0 + 2.0 * k / (grid - 1);
            testYs[k] = target(testXs[k]);
        }

        t.legend("done", "The true curve");
        t.legend("target", "The fitted curve");
        TracedPlane plane = t.plane("data", input.get("plane"));
        double low = plane.yMin();
        double high = plane.yMax();
        List<double[]> truth = new ArrayList<>();
        for (int k = 0; k < grid; k++) {
            truth.add(new double[] {testXs[k], testYs[k]});
        }
        plane.path("truth", truth, false, "done");
        for (int k = 0; k < count; k++) {
            plane.add(xs[k], clamp(ys[k], low, high));
        }
        TracedPlot chart = t.plot("error", List.of("test", "train"), "features", "mean squared error");
        t.set("training points", count);

        int worst = 0;
        double worstError = 0.0;
        double lastError = 0.0;
        for (int index = 0; index < sizes.length; index++) {
            int p = sizes[index];
            double[][] features = new double[count][];
            for (int k = 0; k < count; k++) {
                features[k] = legendre(xs[k], p);
            }
            double[] weights = fit(features, ys, ridge);
            double trainError = meanSquaredError(weights, xs, ys);
            double testError = meanSquaredError(weights, testXs, testYs);
            t.set("features", p);
            // A fit that leaves the picture is drawn along its edge.
            List<double[]> curve = new ArrayList<>();
            for (double x : testXs) {
                curve.add(new double[] {x, clamp(predict(weights, x), low, high)});
            }
            plane.path("fit", curve, false, "target");
            chart.add("train", p, trainError);
            chart.add("test", p, testError);
            if (p == count) {
                String lead = p + " features for " + count + " points: ";
                if (ridge > 1e-6) {
                    t.note(lead + "the fit could reach every point, but the ridge makes the weights that takes too costly");
                } else if (noise == 0.0) {
                    t.note(lead + "one fit passes through them all, and with no noise in the points it lies on the curve");
                } else {
                    t.note(lead + "the fit must pass through every noisy point, and only one fit can");
                }
            }
            if (index == 0 || testError > worstError) {
                worst = p;
                worstError = testError;
            }
            lastError = testError;
        }

        t.set("worst test error at features", worst);
        t.set("worst test error x 1000", thousandths(worstError));
        t.set("last test error x 1000", thousandths(lastError));
        if (worstError > 10.0 * lastError && count - 2 <= worst && worst <= count + 2) {
            t.note("Test error peaks at " + worst + " features, where the model can only just fit the " + count
                    + " points, and falls again beyond");
        } else {
            t.note("No peak stands out near " + count + " features in this sweep");
        }
    }
}
