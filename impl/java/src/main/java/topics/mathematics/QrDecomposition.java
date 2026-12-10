// QR decomposition by Gram-Schmidt: factor A into Q, whose columns are orthonormal, times an upper triangle R.
//
// Take the columns of A in order. Scale the first to length 1: that is q1, and its old length is r11.
// Subtract from every later column its component along q1, recording the amounts in the first row of R.
// What is left of the second column is perpendicular to q1; scale it to length 1 for q2, and so on. This
// is the modified form, which removes each q from the remaining columns as soon as it is known, and loses
// less orthogonality to rounding than the classical form, which projects each column onto all earlier q
// at once.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class QrDecomposition {
    private QrDecomposition() {}

    private static final double EPSILON = 1e-9; // a column shorter than this, once the earlier directions are removed, counts as zero

    /**
     * The square root by Newton's iteration.
     * Written out, with a fixed number of steps, so that all four languages of this site compute
     * exactly the same digits. In your own code, call the library's sqrt.
     */
    public static double squareRoot(double value) {
        if (value <= 0.0) {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 60; step++) {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /** Draw column k of q as an arrow from the origin (only when the columns live in the plane). */
    private static void showColumn(TracedPlane plane, TracedGrid q, int k, String state) {
        if (plane != null) {
            plane.path("column " + (k + 1),
                    List.of(new double[] {0.0, 0.0}, new double[] {q.realValue(0, k), q.realValue(1, k)}), false, state);
        }
    }

    /**
     * Factor in place: q holds A on entry and Q on return, and r receives R.
     * Return false if the columns are linearly dependent, so that some column has nothing left once the
     * directions before it are removed.
     */
    public static boolean gramSchmidt(TracedGrid q, TracedGrid r, TracedPlane plane, Tracer t) {
        int m = q.rows();
        int n = q.cols();
        for (int k = 0; k < n; k++) {
            // The length of what is left of column k.
            double total = 0.0;
            for (int i = 0; i < m; i++) {
                double entry = q.getReal(i, k);
                total += entry * entry;
            }
            double length = squareRoot(total);
            r.setReal(k, k, length);
            if (length < EPSILON) {
                r.mark(k, k, "rejected");
                t.note("Column " + (k + 1) + " is a combination of the columns before it: nothing is left to scale");
                return false;
            }
            for (int i = 0; i < m; i++) {
                double entry = q.getReal(i, k);
                q.setReal(i, k, entry / length);
            }
            for (int i = 0; i < m; i++) {
                q.mark(i, k, "done");
            }
            showColumn(plane, q, k, "done");
            // Remove the direction q_k from every later column, recording how much of it each had.
            for (int j = k + 1; j < n; j++) {
                double dot = 0.0;
                for (int i = 0; i < m; i++) {
                    double unit = q.realValue(i, k);
                    double entry = q.getReal(i, j);
                    dot += unit * entry;
                }
                r.setReal(k, j, dot);
                for (int i = 0; i < m; i++) {
                    double unit = q.realValue(i, k);
                    double entry = q.realValue(i, j);
                    q.setReal(i, j, entry - dot * unit);
                }
                showColumn(plane, q, j, "active");
            }
        }
        return true;
    }

    /**
     * Fill product with QᵀQ, which is the identity when the columns of Q are orthonormal; return the largest
     * distance of any entry from the identity's.
     */
    public static double checkOrthonormal(TracedGrid q, TracedGrid product) {
        int m = q.rows();
        int n = q.cols();
        double worst = 0.0;
        for (int a = 0; a < n; a++) {
            for (int b = 0; b < n; b++) {
                double dot = 0.0;
                for (int i = 0; i < m; i++) {
                    dot += q.realValue(i, a) * q.realValue(i, b);
                }
                product.setReal(a, b, dot);
                double expected = a == b ? 1.0 : 0.0;
                worst = Math.max(worst, Math.abs(dot - expected));
            }
        }
        return worst;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Orthonormal");
        List<Json> matrix = input.get("matrix").asList();
        int m = matrix.size();
        int n = matrix.get(0).size();
        List<String> columns = new ArrayList<>();
        List<String> quotedRows = new ArrayList<>();
        List<String> quotedColumns = new ArrayList<>();
        List<String> rows = new ArrayList<>();
        for (int i = 0; i < m; i++) {
            quotedRows.add("\"" + (i + 1) + "\"");
            List<String> entries = new ArrayList<>();
            for (Json entry : matrix.get(i).asList()) {
                entries.add(String.valueOf(entry.asDouble()));
            }
            rows.add("[" + String.join(", ", entries) + "]");
        }
        for (int j = 0; j < n; j++) {
            columns.add(String.valueOf(j + 1));
            quotedColumns.add("\"" + (j + 1) + "\"");
        }
        String spec = "{\"values\": [" + String.join(", ", rows) + "], \"row_labels\": [" + String.join(", ", quotedRows)
                + "], \"col_labels\": [" + String.join(", ", quotedColumns) + "]}";
        t.grid("A", Json.parse(spec));
        TracedGrid q = t.grid("Q", Json.parse(spec));
        TracedGrid r = t.table("R", columns, columns);
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < i; j++) {
                r.setReal(i, j, 0.0); // R is upper triangular: nothing below the diagonal
            }
        }
        TracedPlane plane = null;
        if (m == 2 && input.has("plane")) {
            plane = t.plane("columns", input.get("plane"));
            for (int j = 0; j < n; j++) {
                plane.path("A column " + (j + 1), List.of(new double[] {0.0, 0.0},
                        new double[] {matrix.get(0).get(j).asDouble(), matrix.get(1).get(j).asDouble()}), false, null);
                showColumn(plane, q, j, "active");
            }
        }
        if (gramSchmidt(q, r, plane, t)) {
            TracedGrid product = t.table("QᵀQ", columns, columns);
            double worst = checkOrthonormal(q, product);
            t.set("largest error in QᵀQ", worst);
            t.note("QᵀQ is the identity: the columns of Q are orthonormal, and A = QR");
        }
    }
}
