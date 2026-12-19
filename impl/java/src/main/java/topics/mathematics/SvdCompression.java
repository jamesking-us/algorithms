// Singular value decomposition of a small grey image, and compression by keeping its first k layers.
//
// Any m-by-n matrix A is a sum of rank-one layers sigma * u * v^T, with orthonormal columns u, orthonormal
// rows v and sigma >= 0 in decreasing order. Find them one at a time: power iteration on A^T A gives the
// row pattern v of the strongest layer, A v gives sigma * u, and subtracting the layer (deflation) leaves a
// residual whose strongest layer is the next one. Keeping the first k layers stores k * (m + n + 1)
// numbers instead of m * n, and the error is exactly what the residual still holds.
package topics.mathematics;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SvdCompression {
    private SvdCompression() {}

    private static final int MAX_STEPS = 500; // power iteration steps allowed per layer
    private static final double SETTLED = 1e-12; // a step that moves the unit vector v by less than this (squared) ends the iteration
    private static final double EMPTY = 1e-20; // a residual holding less than this share of the image's energy is treated as zero
    private static final int SHARP = 3; // field samples along each side of a pixel, so that pixels show as blocks

    /** The ranks whose storage and error are spelled out. */
    private static boolean shown(int k) {
        return k == 1 || k == 2 || k == 4 || k == 8;
    }

    /** Newton's method from above: each step lands nearer the root, until it stops getting smaller. */
    public static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double r = x > 1.0 ? x : 1.0;
        while (true) {
            double next = 0.5 * (r + x / r);
            if (next >= r) {
                return r;
            }
            r = next;
        }
    }

    /** The number to one decimal place, written the same way in every language. */
    private static String decimal(double value) {
        int tenths = (int) (value * 10.0 + 0.5);
        return (tenths / 10) + "." + (tenths % 10);
    }

    /** The sum of the squares of all entries (the squared Frobenius norm), in reading order. */
    private static double energy(double[][] a) {
        double total = 0.0;
        for (double[] row : a) {
            for (double x : row) {
                total += x * x;
            }
        }
        return total;
    }

    private static double sumOfSquares(double[] x) {
        double total = 0.0;
        for (double value : x) {
            total += value * value;
        }
        return total;
    }

    /** The strongest layer of a matrix: sigma, u, v and the number of power iteration steps taken. */
    public record Layer(double sigma, double[] u, double[] v, int steps) {}

    /** Power iteration on A^T A from the unit vector v. */
    public static Layer topLayer(double[][] a, double[] v) {
        int m = a.length;
        int n = a[0].length;
        int steps = 0;
        while (steps < MAX_STEPS) {
            steps++;
            double[] w = new double[m]; // w = A v
            for (int i = 0; i < m; i++) {
                for (int j = 0; j < n; j++) {
                    w[i] += a[i][j] * v[j];
                }
            }
            double[] z = new double[n]; // z = A^T w = A^T A v
            for (int j = 0; j < n; j++) {
                for (int i = 0; i < m; i++) {
                    z[j] += a[i][j] * w[i];
                }
            }
            double length = squareRoot(sumOfSquares(z));
            if (length == 0.0) {
                break;
            }
            double moved = 0.0;
            for (int j = 0; j < n; j++) {
                z[j] /= length;
                moved += (z[j] - v[j]) * (z[j] - v[j]);
            }
            v = z;
            if (moved <= SETTLED) {
                break;
            }
        }
        double[] u = new double[m]; // u = A v / sigma
        for (int i = 0; i < m; i++) {
            for (int j = 0; j < n; j++) {
                u[i] += a[i][j] * v[j];
            }
        }
        double sigma = squareRoot(sumOfSquares(u));
        if (sigma > 0.0) {
            for (int i = 0; i < m; i++) {
                u[i] /= sigma;
            }
        }
        return new Layer(sigma, u, v, steps);
    }

    /** The value rounded to two decimal places, for display. */
    private static double hundredths(double value) {
        int steps = (int) (Math.abs(value) * 100.0 + 0.5);
        if (steps == 0) {
            return 0.0;
        }
        return value < 0.0 ? -steps / 100.0 : steps / 100.0;
    }

    /** Colour the plane with the matrix, row 0 along the top, each entry a square block. */
    private static void show(TracedPlane plane, double[][] a, double lo, double hi) {
        int m = a.length;
        int n = a[0].length;
        plane.setField(SHARP * n, SHARP * m,
                (x, y) -> hundredths(a[m - 1 - Math.min(m - 1, (int) (y + 0.5))][Math.min(n - 1, (int) (x + 0.5))]),
                false, lo, hi);
    }

    private static double brightest(double[][] image) {
        double brightest = image[0][0];
        for (double[] row : image) {
            for (double x : row) {
                brightest = Math.max(brightest, x);
            }
        }
        return brightest;
    }

    /** Peel off up to `ranks` layers, showing each, and return their singular values. */
    public static List<Double> svdCompression(double[][] image, int ranks, Prng prng, TracedPlane sumView,
            TracedPlane residualView, TracedGrid table, Tracer t) {
        int m = image.length;
        int n = image[0].length;
        double[][] residual = new double[m][];
        for (int i = 0; i < m; i++) {
            residual[i] = image[i].clone();
        }
        double[][] approx = new double[m][n];
        double total = energy(image);
        double brightest = brightest(image);
        List<Double> sigmas = new ArrayList<>();
        for (int k = 1; k <= ranks; k++) {
            double[] start = new double[n];
            for (int j = 0; j < n; j++) {
                start[j] = 2.0 * prng.nextDouble() - 1.0;
            }
            double length = squareRoot(sumOfSquares(start));
            for (int j = 0; j < n; j++) {
                start[j] /= length;
            }
            Layer top = topLayer(residual, start);
            sigmas.add(top.sigma());
            for (int i = 0; i < m; i++) {
                for (int j = 0; j < n; j++) {
                    double layer = top.sigma() * top.u()[i] * top.v()[j];
                    residual[i][j] -= layer;
                    approx[i][j] += layer;
                }
            }
            show(sumView, approx, 0.0, brightest);
            show(residualView, residual, -brightest / 4.0, brightest / 4.0);
            double left = energy(residual);
            boolean done = left <= EMPTY * total; // nothing left but rounding error
            double error = done ? 0.0 : 100.0 * squareRoot(left / total);
            int numbers = k * (m + n + 1);
            int row = table.addRow(String.valueOf(k));
            table.setReal(row, 0, top.sigma());
            table.set(row, 1, top.steps());
            table.setReal(row, 2, error);
            table.set(row, 3, numbers);
            t.set("rank", k);
            if (shown(k)) {
                t.note("Rank " + k + ": " + numbers + " numbers instead of " + (m * n) + ", error " + decimal(error) + "%");
            }
            if (done) {
                t.note("Nothing is left: the image has rank " + k + ", and " + k + " layers rebuild it exactly");
                break;
            }
        }
        return sigmas;
    }

    public static void run(Json input, Tracer t) {
        Prng prng = new Prng(input.get("seed").asLong());
        double[][] image;
        if (input.has("image")) {
            List<Json> rows = input.get("image").asList();
            image = new double[rows.size()][];
            for (int r = 0; r < rows.size(); r++) {
                List<Json> row = rows.get(r).asList();
                image[r] = new double[row.size()];
                for (int c = 0; c < row.size(); c++) {
                    image[r][c] = row.get(c).asDouble();
                }
            }
        } else { // random grey levels
            int levels = input.get("levels").asInt();
            int width = input.get("width").asInt();
            int height = input.get("height").asInt();
            image = new double[height][width];
            for (int r = 0; r < height; r++) {
                for (int c = 0; c < width; c++) {
                    image[r][c] = prng.nextInt(levels);
                }
            }
        }
        int m = image.length;
        int n = image[0].length;
        String spec = "{\"x_min\":-0.5,\"x_max\":" + (n - 0.5) + ",\"y_min\":-0.5,\"y_max\":" + (m - 0.5) + "}";
        TracedPlane original = t.plane("image", Json.parse(spec));
        TracedPlane sumView = t.plane("sum of layers", Json.parse(spec));
        TracedPlane residualView = t.plane("residual", Json.parse(spec));
        TracedGrid table = t.table("layers", List.of(), List.of("sigma", "steps", "error %", "numbers"));
        double brightest = brightest(image);
        if (brightest == 0.0) {
            t.note("The image is black all over: there is nothing to compress");
            return;
        }
        show(original, image, 0.0, brightest);
        t.note("The image: " + m + " rows of " + n + " grey levels, " + (m * n) + " numbers");
        svdCompression(image, input.get("ranks").asInt(), prng, sumView, residualView, table, t);
    }
}
