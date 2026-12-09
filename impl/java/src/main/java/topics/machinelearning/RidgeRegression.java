// Ridge and lasso regression: least squares with a price on large coefficients, fitted for a range of prices.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class RidgeRegression {
    private RidgeRegression() {}

    private static final int SAMPLES = 41;

    /** 1, x, x², ..., x^degree: a polynomial in x is a linear model in these. */
    public static double[] features(double x, int degree) {
        double[] row = new double[degree + 1];
        row[0] = 1.0;
        for (int d = 1; d <= degree; d++) {
            row[d] = row[d - 1] * x;
        }
        return row;
    }

    /** 10^exponent by repeated multiplication or division, the same way in every language. */
    public static double powerOfTen(int exponent) {
        double value = 1.0;
        for (int k = 0; k < exponent; k++) {
            value *= 10.0;
        }
        for (int k = 0; k < -exponent; k++) {
            value /= 10.0;
        }
        return value;
    }

    /** Solve a·w = b by Gaussian elimination with partial pivoting. a and b are overwritten. */
    public static double[] solve(double[][] a, double[] b) {
        int n = b.length;
        for (int col = 0; col < n; col++) {
            int pivot = col;
            for (int r = col + 1; r < n; r++) {
                if (Math.abs(a[r][col]) > Math.abs(a[pivot][col])) {
                    pivot = r;
                }
            }
            double[] row = a[col];
            a[col] = a[pivot];
            a[pivot] = row;
            double value = b[col];
            b[col] = b[pivot];
            b[pivot] = value;
            for (int r = col + 1; r < n; r++) {
                double factor = a[r][col] / a[col][col];
                for (int c = col; c < n; c++) {
                    a[r][c] -= factor * a[col][c];
                }
                b[r] -= factor * b[col];
            }
        }
        double[] w = new double[n];
        for (int r = n - 1; r >= 0; r--) {
            double total = b[r];
            for (int c = r + 1; c < n; c++) {
                total -= a[r][c] * w[c];
            }
            w[r] = total / a[r][r];
        }
        return w;
    }

    /**
     * Minimise ½·Σ(y - w·row)² + ½·penalty·Σ w_j² (j ≥ 1) exactly, by solving (XᵀX + penalty·I')·w = Xᵀy.
     * I' is the identity with a 0 for the intercept: the intercept is not shrunk.
     */
    public static double[] fitRidge(double[][] rows, List<Double> ys, double penalty) {
        int size = rows[0].length;
        double[][] a = new double[size][size];
        double[] b = new double[size];
        for (int j = 0; j < size; j++) {
            for (int k = 0; k < size; k++) {
                for (int i = 0; i < rows.length; i++) {
                    a[j][k] += rows[i][j] * rows[i][k];
                }
            }
            for (int i = 0; i < rows.length; i++) {
                b[j] += rows[i][j] * ys.get(i);
            }
            if (j > 0) {
                a[j][j] += penalty;
            }
        }
        return solve(a, b);
    }

    /** Move value towards zero by amount, stopping at zero. */
    public static double softThreshold(double value, double amount) {
        if (value > amount) {
            return value - amount;
        }
        if (value < -amount) {
            return value + amount;
        }
        return 0.0;
    }

    /**
     * Minimise ½·Σ(y - w·row)² + penalty·Σ|w_j| (j ≥ 1) by coordinate descent.
     * Each coordinate in turn is set to its best value with the others held fixed; for the
     * penalised ones that is the least-squares value pulled towards zero, and exactly zero if it
     * is small. Sweeps stop when no coefficient moves by more than 1e-12.
     */
    public static double[] fitLasso(double[][] rows, List<Double> ys, double penalty, int sweeps) {
        int size = rows[0].length;
        double[] w = new double[size];
        double[] residuals = new double[ys.size()];  // what the current coefficients leave unexplained
        for (int i = 0; i < ys.size(); i++) {
            residuals[i] = ys.get(i);
        }
        for (int sweep = 0; sweep < sweeps; sweep++) {
            double largest = 0.0;
            for (int j = 0; j < size; j++) {
                // rho: how well column j explains what the other coefficients leave over.
                double rho = 0.0;
                double norm = 0.0;
                for (int i = 0; i < rows.length; i++) {
                    rho += rows[i][j] * (residuals[i] + rows[i][j] * w[j]);
                    norm += rows[i][j] * rows[i][j];
                }
                if (norm == 0.0) {
                    continue;
                }
                double updated = j == 0 ? rho / norm : softThreshold(rho, penalty) / norm;
                double change = updated - w[j];
                for (int i = 0; i < rows.length; i++) {
                    residuals[i] -= rows[i][j] * change;
                }
                largest = Math.max(largest, Math.abs(change));
                w[j] = updated;
            }
            if (largest < 1e-12) {
                break;
            }
        }
        return w;
    }

    /** The polynomial at x, by Horner's rule. */
    public static double evaluate(double[] w, double x) {
        double value = 0.0;
        for (int j = w.length - 1; j >= 0; j--) {
            value = value * x + w[j];
        }
        return value;
    }

    private static List<double[]> curve(TracedPlane plane, double[] w) {
        List<double[]> line = new ArrayList<>();
        for (int s = 0; s < SAMPLES; s++) {
            double x = plane.xMin() + (plane.xMax() - plane.xMin()) * s / (SAMPLES - 1);
            line.add(new double[] {x, evaluate(w, x)});
        }
        return line;
    }

    /** Fit once for each penalty 10^e, from the smallest. Return the coefficients of every fit. */
    public static List<double[]> regularisedFits(TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t,
            List<Double> xs, List<Double> ys, int degree, String kind, List<Integer> exponents, int sweeps) {
        double[][] rows = new double[xs.size()][];
        for (int i = 0; i < xs.size(); i++) {
            rows[i] = features(xs.get(i), degree);
        }
        List<double[]> fits = new ArrayList<>();
        for (int f = 0; f < exponents.size(); f++) {
            double penalty = powerOfTen(exponents.get(f));
            t.set("lambda", penalty);
            double[] w = kind.equals("ridge") ? fitRidge(rows, ys, penalty) : fitLasso(rows, ys, penalty, sweeps);
            fits.add(w);
            for (int j = 0; j <= degree; j++) {
                table.setReal(f, j, w[j]);
            }
            for (int j = 1; j <= degree; j++) {
                chart.add("w" + j, exponents.get(f), w[j]);
            }
            plane.path("fit", curve(plane, w), false, "path");
            double error = 0.0;
            for (int i = 0; i < xs.size(); i++) {
                double miss = ys.get(i) - evaluate(w, xs.get(i));
                error += miss * miss;
            }
            t.set("training error", error / xs.size());
        }
        return fits;
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Fit");
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Double> xs = new ArrayList<>();
        List<Double> ys = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            plane.add(item.get(0).asDouble(), item.get(1).asDouble());
            xs.add(item.get(0).asDouble());
            ys.add(item.get(1).asDouble());
        }
        int degree = input.get("degree").asInt();
        List<Integer> exponents = new ArrayList<>();
        for (Json e : input.get("exponents").asList()) {
            exponents.add(e.asInt());
        }
        List<String> rowLabels = new ArrayList<>();
        for (int e : exponents) {
            rowLabels.add("10^" + e);
        }
        List<String> colLabels = new ArrayList<>();
        for (int j = 0; j <= degree; j++) {
            colLabels.add("w" + j);
        }
        TracedGrid table = t.table("coefficients", rowLabels, colLabels);
        List<String> series = new ArrayList<>();
        for (int j = 1; j <= degree; j++) {
            series.add("w" + j);
        }
        TracedPlot chart = t.plot("shrinkage", series, "log10 lambda", "coefficient");
        String kind = input.get("kind").asString();
        t.set("penalty", kind);
        regularisedFits(plane, table, chart, t, xs, ys, degree, kind, exponents, input.get("sweeps").asInt());
    }
}
