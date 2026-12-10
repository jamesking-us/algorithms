// Jacobi and Gauss-Seidel iteration: solve Ax = b by solving each equation for its own unknown, over and over.
//
// Equation i gives x_i = (b_i − Σ_(j≠i) a_ij·x_j) / a_ii. Jacobi computes every new x_i from the previous
// sweep's values; Gauss-Seidel uses each new value as soon as it has it, so later equations in the same
// sweep already see it. Both converge when the matrix is strictly diagonally dominant, and Gauss-Seidel
// also whenever it is symmetric positive definite; Gauss-Seidel is usually about twice as fast.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class GaussSeidel {
    private GaussSeidel() {}

    private static final int JACOBI = 0; // the columns of the table of unknowns
    private static final int GAUSS_SEIDEL = 1;
    private static final List<String> NAMES = List.of("Jacobi", "Gauss-Seidel");

    /** The largest |b_i − (Ax)_i|: how far x is from satisfying the worst of the equations. */
    public static double residual(double[][] a, double[] b, double[] x) {
        double worst = 0.0;
        for (int i = 0; i < b.length; i++) {
            double total = b[i];
            for (int j = 0; j < b.length; j++) {
                total -= a[i][j] * x[j];
            }
            worst = Math.max(worst, Math.abs(total));
        }
        return worst;
    }

    /** One Jacobi sweep: every new value is computed from the old ones, and only then are they all written. */
    public static double[] jacobiSweep(double[][] a, double[] b, TracedGrid x) {
        int n = b.length;
        double[] next = new double[n];
        for (int i = 0; i < n; i++) {
            double total = b[i];
            for (int j = 0; j < n; j++) {
                if (j != i) {
                    double known = x.getReal(j, JACOBI); // last sweep's value, even if x_j has a new one already
                    total -= a[i][j] * known;
                }
            }
            next[i] = total / a[i][i];
        }
        for (int i = 0; i < n; i++) {
            x.setReal(i, JACOBI, next[i]);
        }
        return next;
    }

    /** One Gauss-Seidel sweep: each new value is written at once, and the equations after it use it. */
    public static double[] gaussSeidelSweep(double[][] a, double[] b, TracedGrid x, TracedPlane plane) {
        int n = b.length;
        double[] next = new double[n];
        for (int i = 0; i < n; i++) {
            double total = b[i];
            for (int j = 0; j < n; j++) {
                if (j != i) {
                    double known = x.getReal(j, GAUSS_SEIDEL); // the newest value of x_j
                    total -= a[i][j] * known;
                }
            }
            next[i] = total / a[i][i];
            x.setReal(i, GAUSS_SEIDEL, next[i]);
            if (plane != null) { // one unknown changes at a time: a step parallel to an axis
                plane.extend("Gauss-Seidel", x.realValue(0, GAUSS_SEIDEL), x.realValue(1, GAUSS_SEIDEL));
            }
        }
        return next;
    }

    /**
     * Run both methods side by side from the values in x, until each satisfies every equation to within
     * tolerance or maxIterations sweeps have been made. Return the sweeps each needed, or −1 if it did not converge.
     */
    public static int[] iterate(double[][] a, double[] b, TracedGrid x, TracedPlot chart, TracedPlane plane,
            double tolerance, int maxIterations, Tracer t) {
        int n = b.length;
        double[][] values = new double[2][n];
        for (int method : new int[] {JACOBI, GAUSS_SEIDEL}) {
            for (int i = 0; i < n; i++) {
                values[method][i] = x.realValue(i, method);
            }
        }
        boolean[] running = {true, true};
        int[] sweeps = {-1, -1};
        for (int method : new int[] {JACOBI, GAUSS_SEIDEL}) {
            chart.add(NAMES.get(method), 0, residual(a, b, values[method]));
        }
        for (int k = 1; k <= maxIterations; k++) {
            t.set("iteration", k);
            for (int method : new int[] {JACOBI, GAUSS_SEIDEL}) {
                if (!running[method]) {
                    continue;
                }
                if (method == JACOBI) {
                    values[method] = jacobiSweep(a, b, x);
                    if (plane != null) { // every unknown changes at once: a diagonal step
                        plane.extend("Jacobi", values[method][0], values[method][1]);
                    }
                } else {
                    values[method] = gaussSeidelSweep(a, b, x, plane);
                }
                double error = residual(a, b, values[method]);
                chart.add(NAMES.get(method), k, error);
                if (error <= tolerance) {
                    running[method] = false;
                    sweeps[method] = k;
                    for (int i = 0; i < n; i++) {
                        x.mark(i, method, "done");
                    }
                    t.note(NAMES.get(method) + " satisfies every equation to within the tolerance after " + k + " sweeps");
                }
            }
            if (!running[JACOBI] && !running[GAUSS_SEIDEL]) {
                return sweeps;
            }
        }
        for (int method : new int[] {JACOBI, GAUSS_SEIDEL}) {
            if (running[method]) {
                for (int i = 0; i < n; i++) {
                    x.mark(i, method, "rejected");
                }
                t.note(NAMES.get(method) + " has not converged after " + maxIterations + " sweeps");
            }
        }
        return sweeps;
    }

    /** The two ends, at the edges of the plane, of the line a·x + b·y = rhs that equation row describes. */
    public static List<double[]> equationLine(double[] row, double rhs, TracedPlane plane) {
        if (Math.abs(row[1]) >= Math.abs(row[0])) {
            return List.of(new double[] {plane.xMin(), (rhs - row[0] * plane.xMin()) / row[1]},
                    new double[] {plane.xMax(), (rhs - row[0] * plane.xMax()) / row[1]});
        }
        return List.of(new double[] {(rhs - row[1] * plane.yMin()) / row[0], plane.yMin()},
                new double[] {(rhs - row[1] * plane.yMax()) / row[0], plane.yMax()});
    }

    public static void run(Json input, Tracer t) {
        Json matrix = input.get("matrix");
        int n = input.get("b").size();
        double[][] a = new double[n][n];
        double[] b = new double[n];
        List<String> rows = new ArrayList<>();
        List<String> unknowns = new ArrayList<>();
        List<String> rowLabels = new ArrayList<>();
        List<String> colLabels = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            List<String> augmented = new ArrayList<>();
            for (int j = 0; j < n; j++) {
                a[i][j] = matrix.get(i).get(j).asDouble();
                augmented.add(String.valueOf(a[i][j]));
            }
            b[i] = input.get("b").get(i).asDouble();
            augmented.add(String.valueOf(b[i]));
            rows.add("[" + String.join(", ", augmented) + "]");
            unknowns.add("x" + (i + 1));
            rowLabels.add("\"" + (i + 1) + "\"");
            colLabels.add("\"x" + (i + 1) + "\"");
        }
        colLabels.add("\"b\"");
        t.grid("equations", Json.parse("{\"values\": [" + String.join(", ", rows) + "], \"row_labels\": ["
                + String.join(", ", rowLabels) + "], \"col_labels\": [" + String.join(", ", colLabels) + "]}"));
        TracedGrid x = t.table("x", unknowns, NAMES);
        TracedPlot chart = t.plot("residual", NAMES, "sweep", "largest residual");
        Json start = input.get("start");
        TracedPlane plane = null;
        if (n == 2 && input.has("plane")) {
            t.legend("frontier", "Jacobi");
            t.legend("path", "Gauss-Seidel");
            plane = t.plane("iterates", input.get("plane"));
            for (int i = 0; i < n; i++) {
                plane.path("equation " + (i + 1), equationLine(a[i], b[i], plane), false, null);
            }
            plane.path("Jacobi", List.of(new double[] {start.get(0).asDouble(), start.get(1).asDouble()}), false,
                    "frontier");
            plane.path("Gauss-Seidel", List.of(new double[] {start.get(0).asDouble(), start.get(1).asDouble()}), false,
                    "path");
        }
        for (int i = 0; i < n; i++) {
            for (int method : new int[] {JACOBI, GAUSS_SEIDEL}) {
                x.setReal(i, method, start.get(i).asDouble());
            }
        }
        iterate(a, b, x, chart, plane, input.get("tolerance").asDouble(), input.get("max_iterations").asInt(), t);
    }
}
