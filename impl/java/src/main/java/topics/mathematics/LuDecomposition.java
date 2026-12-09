// LU decomposition: factor a matrix into a lower and an upper triangle once, then solve with it by substitution.
//
// Doolittle's form with partial pivoting: elimination turns A into the upper triangle U, the multiplier
// used to clear each entry is kept in the lower triangle L, and the rows are reordered so that each pivot
// is the largest available. Then PA = LU, and Ax = b is solved as Ly = Pb (forward substitution) followed
// by Ux = y (back substitution). A second right-hand side costs only the two substitutions.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LuDecomposition {
    private LuDecomposition() {}

    private static final double EPSILON = 1e-9; // a pivot smaller than this counts as zero

    /** Exchange the first {@code columns} entries of rows a and b. */
    private static void swapRows(TracedGrid m, int a, int b, int columns) {
        for (int j = 0; j < columns; j++) {
            double upper = m.realValue(a, j);
            double lower = m.realValue(b, j);
            m.setReal(a, j, lower);
            m.setReal(b, j, upper);
        }
    }

    /**
     * Factor in place: u holds A on entry and U on return, l receives L, and order[i] is the equation now in row i.
     * Return false if the matrix is singular (no pivot can be found for some column).
     */
    public static boolean decompose(TracedGrid u, TracedGrid l, TracedArray order, Tracer t) {
        int n = u.rows();
        for (int i = 0; i < n; i++) {
            l.setReal(i, i, 1.0); // Doolittle's choice: L has ones on its diagonal
        }
        for (int k = 0; k < n; k++) {
            // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
            int pivotRow = k;
            double largest = Math.abs(u.getReal(k, k));
            for (int i = k + 1; i < n; i++) {
                double size = Math.abs(u.getReal(i, k));
                if (size > largest) {
                    pivotRow = i;
                    largest = size;
                }
            }
            if (largest < EPSILON) {
                for (int i = k; i < n; i++) {
                    u.mark(i, k, "rejected");
                }
                t.note("Column " + (k + 1)
                        + " has no usable pivot: the matrix is singular and has no LU factors with a nonzero diagonal");
                return false;
            }
            if (pivotRow != k) {
                t.note("Swap rows " + (k + 1) + " and " + (pivotRow + 1) + ", in U and in the part of L already filled");
                swapRows(u, k, pivotRow, n);
                swapRows(l, k, pivotRow, k);
                order.swap(k, pivotRow);
            }
            u.mark(k, k, "pivot");
            double pivot = u.realValue(k, k);
            // Clear column k below the pivot, and remember each multiplier in L.
            for (int i = k + 1; i < n; i++) {
                double factor = u.getReal(i, k) / pivot;
                l.setReal(i, k, factor);
                for (int j = k + 1; j < n; j++) {
                    double above = u.getReal(k, j);
                    double here = u.getReal(i, j);
                    u.setReal(i, j, here - factor * above);
                }
                u.setReal(i, k, 0.0);
            }
            u.mark(k, k, "done");
        }
        return true;
    }

    /** Solve with the factors. vectors has columns b, Pb, y and x, one row per equation; b is filled in. */
    public static double[] solve(TracedGrid u, TracedGrid l, TracedArray order, TracedGrid vectors) {
        int n = u.rows();
        for (int i = 0; i < n; i++) {
            int source = order.get(i) - 1;
            double entry = vectors.getReal(source, 0);
            vectors.setReal(i, 1, entry); // Pb: b in the pivoted order
        }
        // Forward substitution, Ly = Pb, top row first. L has ones on its diagonal, so nothing is divided.
        for (int i = 0; i < n; i++) {
            double total = vectors.getReal(i, 1);
            for (int j = 0; j < i; j++) {
                double entry = l.getReal(i, j);
                double known = vectors.getReal(j, 2);
                total -= entry * known;
            }
            vectors.setReal(i, 2, total);
        }
        // Back substitution, Ux = y, bottom row first.
        double[] x = new double[n];
        for (int i = n - 1; i >= 0; i--) {
            double total = vectors.getReal(i, 2);
            for (int j = i + 1; j < n; j++) {
                double entry = u.getReal(i, j);
                double known = vectors.getReal(j, 3);
                total -= entry * known;
            }
            x[i] = total / u.getReal(i, i);
            vectors.setReal(i, 3, x[i]);
            vectors.mark(i, 3, "done");
        }
        return x;
    }

    public static void run(Json input, Tracer t) {
        List<Json> matrix = input.get("matrix").asList();
        int n = matrix.size();
        List<String> labels = new ArrayList<>();
        List<String> quoted = new ArrayList<>();
        List<String> rows = new ArrayList<>();
        int[] equations = new int[n];
        for (int i = 0; i < n; i++) {
            labels.add(String.valueOf(i + 1));
            quoted.add("\"" + (i + 1) + "\"");
            List<String> entries = new ArrayList<>();
            for (Json entry : matrix.get(i).asList()) {
                entries.add(String.valueOf(entry.asDouble()));
            }
            rows.add("[" + String.join(", ", entries) + "]");
            equations[i] = i + 1;
        }
        String names = "[" + String.join(", ", quoted) + "]";
        TracedGrid u = t.grid("U", Json.parse("{\"values\": [" + String.join(", ", rows) + "], \"row_labels\": " + names
                + ", \"col_labels\": " + names + "}"));
        TracedGrid l = t.table("L", labels, labels);
        TracedArray order = t.array("order", equations);
        TracedGrid vectors = t.table("vectors", labels, List.of("b", "Pb", "y", "x"));
        for (int i = 0; i < n; i++) {
            vectors.setReal(i, 0, input.get("b").get(i).asDouble());
        }
        if (decompose(u, l, order, t)) {
            solve(u, l, order, vectors);
        }
    }
}
