// k-fold cross-validation: estimate how well a model will do on new data, using only the data you have.
//
// The points are dealt into k folds. Each fold in turn is held out: the model is fitted to the other k - 1 folds and
// its error measured on the fold it never saw. The k errors are averaged. Here this chooses a polynomial's degree,
// and the choice is then checked against points held back from the start. A second mode shows leakage: choosing
// features with all the data before splitting it lets the held-out folds influence the model they are meant to test.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class CrossValidation {
    private CrossValidation() {}

    /** Added to the diagonal so a fit with fewer points than coefficients still has one answer. */
    static final double RIDGE = 1e-6;

    /** A fitted curve is drawn through this many points. */
    static final int CURVE = 41;

    /** Gaussian elimination with partial pivoting (the first of equal pivots wins). */
    static double[] solve(double[][] matrix, double[] right) {
        int n = right.length;
        double[][] a = new double[n][n + 1];
        for (int r = 0; r < n; r++) {
            System.arraycopy(matrix[r], 0, a[r], 0, n);
            a[r][n] = right[r];
        }
        for (int col = 0; col < n; col++) {
            int pivot = col;
            for (int r = col + 1; r < n; r++) {
                if (Math.abs(a[r][col]) > Math.abs(a[pivot][col])) {
                    pivot = r;
                }
            }
            double[] swap = a[col];
            a[col] = a[pivot];
            a[pivot] = swap;
            for (int r = col + 1; r < n; r++) {
                double factor = a[r][col] / a[col][col];
                for (int c = col; c <= n; c++) {
                    a[r][c] -= factor * a[col][c];
                }
            }
        }
        double[] solution = new double[n];
        for (int r = n - 1; r >= 0; r--) {
            double total = a[r][n];
            for (int c = r + 1; c < n; c++) {
                total -= a[r][c] * solution[c];
            }
            solution[r] = total / a[r][r];
        }
        return solution;
    }

    /** The coefficients minimising the squared error, from the normal equations (XᵀX + ridge·I) w = Xᵀy. */
    static double[] leastSquares(List<double[]> rows, List<Double> targets) {
        int size = rows.get(0).length;
        double[][] matrix = new double[size][size];
        double[] right = new double[size];
        for (int k = 0; k < rows.size(); k++) {
            double[] row = rows.get(k);
            for (int i = 0; i < size; i++) {
                right[i] += row[i] * targets.get(k);
                for (int j = 0; j < size; j++) {
                    matrix[i][j] += row[i] * row[j];
                }
            }
        }
        for (int i = 0; i < size; i++) {
            matrix[i][i] += RIDGE;
        }
        return solve(matrix, right);
    }

    static double[] powers(double x, int degree) {
        double[] row = new double[degree + 1];
        row[0] = 1.0;
        for (int d = 1; d <= degree; d++) {
            row[d] = row[d - 1] * x;
        }
        return row;
    }

    /** Horner's rule. */
    static double evaluate(double[] coefficients, double x) {
        double total = 0.0;
        for (int k = coefficients.length - 1; k >= 0; k--) {
            total = total * x + coefficients[k];
        }
        return total;
    }

    static double squareError(double[] coefficients, double[] xs, double[] ys, List<Integer> members) {
        double total = 0.0;
        for (int k : members) {
            double miss = evaluate(coefficients, xs[k]) - ys[k];
            total += miss * miss;
        }
        return total / members.size();
    }

    static double[] fit(double[] xs, double[] ys, List<Integer> members, int degree) {
        List<double[]> rows = new ArrayList<>();
        List<Double> targets = new ArrayList<>();
        for (int k : members) {
            rows.add(powers(xs[k], degree));
            targets.add(ys[k]);
        }
        return leastSquares(rows, targets);
    }

    /** Shuffle the points, then deal them round the folds like cards: fold[k] is point k's fold. */
    static int[] deal(Prng prng, int count, int folds) {
        List<Integer> order = range(0, count);
        prng.shuffle(order);
        int[] fold = new int[count];
        for (int position = 0; position < count; position++) {
            fold[order.get(position)] = position % folds;
        }
        return fold;
    }

    /** The fitted polynomial across the plane, clipped to its height so a wild fit stays on the picture. */
    static List<double[]> curve(double[] coefficients, TracedPlane plane) {
        List<double[]> line = new ArrayList<>();
        for (int s = 0; s < CURVE; s++) {
            double x = plane.xMin() + (plane.xMax() - plane.xMin()) * s / (CURVE - 1);
            double y = evaluate(coefficients, x);
            line.add(new double[] {x, y < plane.yMin() ? plane.yMin() : (y > plane.yMax() ? plane.yMax() : y)});
        }
        return line;
    }

    private static List<Integer> range(int from, int to) {
        List<Integer> out = new ArrayList<>();
        for (int k = from; k < to; k++) {
            out.add(k);
        }
        return out;
    }

    private static List<Integer> members(List<Integer> training, int[] fold, int f, boolean inside) {
        List<Integer> out = new ArrayList<>();
        for (int k : training) {
            if ((fold[k] == f) == inside) {
                out.add(k);
            }
        }
        return out;
    }

    static void chooseDegree(Json input, Tracer t) {
        Prng prng = new Prng(input.get("seed").asLong());
        int count = input.get("points").asInt();
        int testCount = input.get("test").asInt();
        double noise = input.get("noise").asDouble();
        double[] xs = new double[count + testCount];
        double[] ys = new double[count + testCount];
        for (int n = 0; n < count + testCount; n++) {
            double x = prng.nextDouble() * 2.0 - 1.0;
            xs[n] = x;
            double wobble = prng.nextGaussian();
            ys[n] = Fmath.sin(3.0 * x) + noise * wobble;
        }
        List<Integer> training = range(0, count);
        List<Integer> test = range(count, count + testCount);
        int folds = input.get("folds").asInt();
        int repeats = input.get("repeats").asInt();
        int degrees = input.get("degrees").asInt();
        boolean detailed = repeats == 1 && folds <= 5;
        t.legend("active", "Held-out fold");
        t.legend("done", "Chosen degree");
        t.legend("target", "Lowest test error");

        TracedPlane plane = t.plane("data", input.get("plane"));
        int[] dots = new int[count];
        for (int k : training) {
            dots[k] = plane.add(xs[k], ys[k]);
        }
        for (int k : test) {
            int point = plane.add(xs[k], ys[k], null, "diamond");
            plane.mark(point, "visited");
        }
        List<int[]> shuffles = new ArrayList<>();
        for (int r = 0; r < repeats; r++) {
            shuffles.add(deal(prng, count, folds));
        }
        for (int k : training) {
            plane.group(dots[k], shuffles.get(0)[k]);
        }
        List<String> rowNames = new ArrayList<>();
        for (int d = 0; d <= degrees; d++) {
            rowNames.add("degree " + d);
        }
        TracedGrid table = t.table("errors", rowNames, List.of("training", "validation", "test"));
        List<String> names = new ArrayList<>(List.of("training", "test"));
        for (int r = 0; r < repeats; r++) {
            names.add(repeats > 1 ? "validation " + (r + 1) : "validation");
        }
        TracedPlot chart = t.plot("mean squared error", names, "degree", "mean squared error", new PlotOptions().logY());
        t.set("folds", folds);

        double[] validation = new double[degrees + 1];
        double[] testErrors = new double[degrees + 1];
        for (int degree = 0; degree <= degrees; degree++) {
            double[] everything = fit(xs, ys, training, degree);
            plane.path("fit on all points", curve(everything, plane), false, "path");
            double total = 0.0;
            for (int r = 0; r < repeats; r++) {
                double foldTotal = 0.0;
                for (int f = 0; f < folds; f++) {
                    List<Integer> held = members(training, shuffles.get(r), f, true);
                    List<Integer> kept = members(training, shuffles.get(r), f, false);
                    double[] coefficients = fit(xs, ys, kept, degree);
                    double error = squareError(coefficients, xs, ys, held);
                    foldTotal += error;
                    if (detailed) {
                        List<Integer> heldDots = new ArrayList<>();
                        for (int k : held) {
                            heldDots.add(dots[k]);
                        }
                        plane.markAll(heldDots, "active");
                        plane.path("fit without the fold", curve(coefficients, plane), false, "frontier");
                        t.set("fold error", error);
                        plane.markAll(heldDots, "idle");
                    }
                }
                chart.add(names.get(2 + r), degree, foldTotal / folds);
                total += foldTotal / folds;
            }
            validation[degree] = total / repeats;
            testErrors[degree] = squareError(everything, xs, ys, test);
            double trainingError = squareError(everything, xs, ys, training);
            table.setReal(degree, 0, trainingError);
            table.setReal(degree, 1, validation[degree]);
            table.setReal(degree, 2, testErrors[degree]);
            chart.add("training", degree, trainingError);
            chart.add("test", degree, testErrors[degree]);
        }

        int chosen = 0;
        int best = 0;
        for (int degree = 1; degree <= degrees; degree++) {
            if (validation[degree] < validation[chosen]) {
                chosen = degree;
            }
            if (testErrors[degree] < testErrors[best]) {
                best = degree;
            }
        }
        table.mark(chosen, 1, "done");
        table.mark(best, 2, "target");
        plane.path("fit on all points", curve(fit(xs, ys, training, chosen), plane), false, "path");
        t.set("chosen degree", chosen);
        if (chosen == best) {
            t.note("Cross-validation picks degree " + chosen + ", which is also the degree with the lowest error on the "
                    + test.size() + " held-back points");
        } else {
            t.note("Cross-validation picks degree " + chosen + "; on the " + test.size() + " held-back points degree "
                    + best + " would have done best");
        }
        if (folds == count) {
            t.note("Leave-one-out: every model is fitted to all points but one, so the estimate is nearly free of the"
                    + " pessimism of smaller training sets, and no shuffle can change it");
        } else if (repeats > 1) {
            t.note("With " + folds + " folds each model sees only " + (count - count / folds) + " of the " + count
                    + " points, and each shuffle of the same points gives a different validation curve");
        }
    }

    /** Newton's method for the square root: the same steps in every language. */
    static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double guess = x > 1.0 ? x : 1.0;
        for (int n = 0; n < 80; n++) {
            double better = 0.5 * (guess + x / guess);
            if (better >= guess) {
                break;
            }
            guess = better;
        }
        return guess;
    }

    /** Pearson's correlation over the listed rows. */
    static double correlation(double[] xs, double[] ys, List<Integer> members) {
        double meanX = 0.0;
        double meanY = 0.0;
        for (int k : members) {
            meanX += xs[k];
            meanY += ys[k];
        }
        meanX /= members.size();
        meanY /= members.size();
        double cross = 0.0;
        double squareX = 0.0;
        double squareY = 0.0;
        for (int k : members) {
            cross += (xs[k] - meanX) * (ys[k] - meanY);
            squareX += (xs[k] - meanX) * (xs[k] - meanX);
            squareY += (ys[k] - meanY) * (ys[k] - meanY);
        }
        double spread = squareRoot(squareX * squareY);
        return spread > 0.0 ? cross / spread : 0.0;
    }

    /**
     * The `count` features most correlated with the target over these rows (by size; the first on a tie). Each
     * feature's correlation is written into the table and the chosen ones are marked.
     */
    static List<Integer> strongest(double[][] columns, double[] ys, List<Integer> members, int count, TracedGrid table,
            int column) {
        double[] scores = new double[columns.length];
        for (int j = 0; j < columns.length; j++) {
            double r = correlation(columns[j], ys, members);
            table.setReal(j, column, r);
            scores[j] = r * r;
        }
        List<Integer> chosen = new ArrayList<>();
        for (int n = 0; n < count; n++) {
            int best = -1;
            for (int j = 0; j < columns.length; j++) {
                if (!chosen.contains(j) && (best < 0 || scores[j] > scores[best])) {
                    best = j;
                }
            }
            chosen.add(best);
            table.mark(best, column, "target");
        }
        Collections.sort(chosen);
        return chosen;
    }

    /** Fit y = w0 + Σ w_j·feature_j on fitRows by least squares; the mean squared error on testRows. */
    static double regressionError(double[][] columns, double[] ys, List<Integer> chosen, List<Integer> fitRows,
            List<Integer> testRows) {
        List<double[]> rows = new ArrayList<>();
        List<Double> targets = new ArrayList<>();
        for (int k : fitRows) {
            double[] row = new double[chosen.size() + 1];
            row[0] = 1.0;
            for (int c = 0; c < chosen.size(); c++) {
                row[c + 1] = columns[chosen.get(c)][k];
            }
            rows.add(row);
            targets.add(ys[k]);
        }
        double[] weights = leastSquares(rows, targets);
        double total = 0.0;
        for (int k : testRows) {
            double guess = weights[0];
            for (int c = 0; c < chosen.size(); c++) {
                guess += weights[c + 1] * columns[chosen.get(c)][k];
            }
            total += (guess - ys[k]) * (guess - ys[k]);
        }
        return total / testRows.size();
    }

    /** Pure noise: no feature has anything to do with the target. Any skill an estimate reports is imagined. */
    static void leak(Json input, Tracer t) {
        Prng prng = new Prng(input.get("seed").asLong());
        int count = input.get("points").asInt();
        int total = count + input.get("test").asInt();
        int width = input.get("features").asInt();
        double[][] columns = new double[width][total];
        for (int j = 0; j < width; j++) {
            for (int k = 0; k < total; k++) {
                columns[j][k] = prng.nextGaussian();
            }
        }
        double[] ys = new double[total];
        for (int k = 0; k < total; k++) {
            ys[k] = prng.nextGaussian();
        }
        List<Integer> training = range(0, count);
        List<Integer> test = range(count, total);
        int folds = input.get("folds").asInt();
        int select = input.get("select").asInt();
        int[] fold = deal(prng, count, folds);
        t.legend("target", "Selected feature");
        t.legend("rejected", "Optimistic estimate");

        List<String> features = new ArrayList<>();
        for (int j = 0; j < width; j++) {
            features.add("x" + (j + 1));
        }
        List<String> subsets = new ArrayList<>(List.of("all points"));
        for (int f = 0; f < folds; f++) {
            subsets.add("without fold " + (f + 1));
        }
        TracedGrid table = t.table("correlation with y", features, subsets);
        TracedGrid estimates = t.table("estimates", List.of("leaky CV", "honest CV", "new points", "guess the mean"),
                List.of("mean squared error"));
        TracedPlot chart = t.plot("error per fold", List.of("leaky", "honest"), "fold", "mean squared error");
        t.note(width + " features of pure noise and a target of pure noise: no model can beat guessing the mean on new points");

        // Leaky: choose the features with every point, then cross-validate only the fitting.
        List<Integer> leaked = strongest(columns, ys, training, select, table, 0);
        t.note("Choose the " + select + " features most correlated with y over all " + count + " points, before any split");
        double leakyTotal = 0.0;
        double honestTotal = 0.0;
        for (int f = 0; f < folds; f++) {
            List<Integer> held = members(training, fold, f, true);
            List<Integer> kept = members(training, fold, f, false);
            double leaky = regressionError(columns, ys, leaked, kept, held);
            chart.add("leaky", f + 1, leaky);
            leakyTotal += leaky;
            // Honest: the choice of features is part of the model, so it is made again without the held-out fold.
            List<Integer> own = strongest(columns, ys, kept, select, table, f + 1);
            double honest = regressionError(columns, ys, own, kept, held);
            chart.add("honest", f + 1, honest);
            honestTotal += honest;
        }
        estimates.setReal(0, 0, leakyTotal / folds);
        estimates.setReal(1, 0, honestTotal / folds);
        estimates.setReal(2, 0, regressionError(columns, ys, leaked, training, test));
        double mean = 0.0;
        for (int k : training) {
            mean += ys[k];
        }
        mean /= count;
        double guess = 0.0;
        for (int k : test) {
            guess += (ys[k] - mean) * (ys[k] - mean);
        }
        estimates.setReal(3, 0, guess / test.size());
        if (leakyTotal < honestTotal) {
            estimates.mark(0, 0, "rejected");
            t.note("The leaky estimate is lower than the honest one: the held-out folds helped choose the features, so"
                    + " they were never really held out");
        } else {
            t.note("Here the leaky estimate happens not to be lower: the leak is a bias on average, not a guarantee in"
                    + " every draw");
        }
    }

    public static void run(Json input, Tracer t) {
        if (input.get("mode").asString().equals("selection")) {
            leak(input, t);
        } else {
            chooseDegree(input, t);
        }
    }
}
