// Strassen multiplication: multiply two matrices with seven half-size products instead of eight.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** One multiplication, drawn as the tree of the calls it makes. */
public final class StrassenMultiplication {
    /** The seven products, written with the quarters of the two matrices a call is given. */
    private static final String[] PRODUCTS = {
        "(A11 + A22) × (B11 + B22)",
        "(A21 + A22) × B11",
        "A11 × (B12 − B22)",
        "A22 × (B21 − B11)",
        "(A11 + A12) × B22",
        "(A21 − A11) × (B11 + B12)",
        "(A12 − A22) × (B21 + B22)",
    };

    /** The quarters of the result, in reading order: C11, C12, C21, C22. */
    private static final String[] QUARTERS = {"M1 + M4 − M5 + M7", "M3 + M5", "M2 + M4", "M1 − M2 + M3 + M6"};

    private final Tracer t;
    private final TracedNodes calls;
    private int multiplications; // how many products of two numbers have been needed
    private boolean explained; // whether the note about undrawn products has been given

    public StrassenMultiplication(Tracer t) {
        this.t = t;
        calls = t.nodes("calls", "tree");
    }

    private static int[][] add(int[][] x, int[][] y) {
        int n = x.length;
        int[][] sum = new int[n][n];
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                sum[r][c] = x[r][c] + y[r][c];
            }
        }
        return sum;
    }

    private static int[][] subtract(int[][] x, int[][] y) {
        int n = x.length;
        int[][] difference = new int[n][n];
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < n; c++) {
                difference[r][c] = x[r][c] - y[r][c];
            }
        }
        return difference;
    }

    /** The quarter of x whose first cell is (top, left). */
    private static int[][] quarter(int[][] x, int top, int left) {
        int half = x.length / 2;
        int[][] part = new int[half][half];
        for (int r = 0; r < half; r++) {
            for (int c = 0; c < half; c++) {
                part[r][c] = x[top + r][left + c];
            }
        }
        return part;
    }

    /** Put four quarters back together. */
    private static int[][] join(int[][] c11, int[][] c12, int[][] c21, int[][] c22) {
        int half = c11.length;
        int[][] whole = new int[2 * half][2 * half];
        for (int r = 0; r < half; r++) {
            for (int c = 0; c < half; c++) {
                whole[r][c] = c11[r][c];
                whole[r][half + c] = c12[r][c];
                whole[half + r][c] = c21[r][c];
                whole[half + r][half + c] = c22[r][c];
            }
        }
        return whole;
    }

    /**
     * Return a times b. Both are n by n, and n is a power of two.
     * node is this call's node in the tree, or null if the call is not drawn.
     */
    public int[][] multiply(int[][] a, int[][] b, TracedNode node) {
        int n = a.length;
        if (n == 1) {
            multiplications++;
            return new int[][] {{a[0][0] * b[0][0]}}; // the base case: one multiplication of two numbers
        }
        int half = n / 2;
        int[][] a11 = quarter(a, 0, 0), a12 = quarter(a, 0, half), a21 = quarter(a, half, 0), a22 = quarter(a, half, half);
        int[][] b11 = quarter(b, 0, 0), b12 = quarter(b, 0, half), b21 = quarter(b, half, 0), b22 = quarter(b, half, half);
        int[][] m1 = product(1, add(a11, a22), add(b11, b22), node);
        int[][] m2 = product(2, add(a21, a22), b11, node);
        int[][] m3 = product(3, a11, subtract(b12, b22), node);
        int[][] m4 = product(4, a22, subtract(b21, b11), node);
        int[][] m5 = product(5, add(a11, a12), b22, node);
        int[][] m6 = product(6, subtract(a21, a11), add(b11, b12), node);
        int[][] m7 = product(7, subtract(a12, a22), add(b21, b22), node);
        int[][] c11 = add(subtract(add(m1, m4), m5), m7);
        int[][] c12 = add(m3, m5);
        int[][] c21 = add(m2, m4);
        int[][] c22 = add(add(subtract(m1, m2), m3), m6);
        return join(c11, c12, c21, c22);
    }

    /**
     * Return x times y, which is product M-number of the call drawn at parent.
     *
     * <p>The first product of a drawn call is drawn in full. Each of the other six is a single
     * node: it is computed in the same way, without drawing the calls below it.
     */
    private int[][] product(int number, int[][] x, int[][] y, TracedNode parent) {
        if (parent == null) {
            return multiply(x, y, null);
        }
        t.set("M" + number, PRODUCTS[number - 1]);
        TracedNode node = calls.create(x.length, "M" + number);
        parent.setChild(String.valueOf(number), node);
        return call(node, x, y, number == 1);
    }

    /** Run the call drawn at node and return x times y. Its own seven products are drawn only if inFull. */
    private int[][] call(TracedNode node, int[][] x, int[][] y, boolean inFull) {
        int n = x.length;
        if (n == 1) {
            t.enter("multiply", "a", x[0][0], "b", y[0][0]);
        } else {
            t.enter("multiply", "n", n);
            if (!inFull && !explained) {
                explained = true;
                t.note("From here on a product of two matrices is a single node. It makes seven products "
                        + "of its own in the same way, and only the count of multiplications shows them");
            }
        }
        node.mark("active");
        int[][] result = multiply(x, y, inFull ? node : null);
        if (n == 1) {
            node.note(String.valueOf(result[0][0]));
        }
        node.mark("done");
        if (n == 1 || !inFull) {
            t.set("multiplications", multiplications); // otherwise the calls below have shown it already
        }
        t.exit();
        return result;
    }

    /** The numbers of a table in the standard input shape. */
    private static int[][] valuesOf(Json table) {
        List<Json> rows = table.get("values").asList();
        int[][] values = new int[rows.size()][];
        for (int r = 0; r < rows.size(); r++) {
            values[r] = rows.get(r).asIntArray();
        }
        return values;
    }

    /**
     * Return the product of two n by n matrices of integers, where n is a power of two.
     * a and b are tables in the standard input shape: values and the labels of the rows and columns.
     */
    public static int[][] strassen(Json a, Json b, Tracer t) {
        int[][] aValues = valuesOf(a);
        int[][] bValues = valuesOf(b);
        int n = aValues.length;
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            labels.add(String.valueOf(k + 1));
        }
        t.grid("A", a);
        t.grid("B", b);
        TracedGrid c = t.table("C", labels, labels);
        t.set("schoolbook multiplications", n * n * n);

        StrassenMultiplication work = new StrassenMultiplication(t);
        TracedNode root = work.calls.create(n, "A×B");
        int[][] product = work.call(root, aValues, bValues, true);

        if (n == 1) {
            c.set(0, 0, product[0][0]);
            return product;
        }
        int half = n / 2;
        for (int k = 0; k < 4; k++) {
            int top = half * (k / 2);
            int left = half * (k % 2);
            t.set("C" + (k / 2 + 1) + (k % 2 + 1), QUARTERS[k]);
            for (int r = top; r < top + half; r++) {
                for (int col = left; col < left + half; col++) {
                    c.set(r, col, product[r][col]);
                }
            }
        }
        return product;
    }

    public static void run(Json input, Tracer t) {
        strassen(input.get("a"), input.get("b"), t);
    }
}
