// Pascal's triangle: each row of binomial coefficients is built from the row above, every entry the sum of the two above it.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class PascalsTriangle {
    private PascalsTriangle() {}

    private static List<String> labels(int count) {
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            labels.add(String.valueOf(k));
        }
        return labels;
    }

    /**
     * Fill a table with rows 0 to rows - 1 of the triangle: row n, column k holds C(n, k), the ways to choose k of n.
     * rows must be at most 32, so that every entry is below 2^31.
     */
    public static TracedGrid build(int rows, Tracer t) {
        TracedGrid triangle = t.table("triangle", labels(rows), labels(rows));
        for (int n = 0; n < rows; n++) {
            triangle.set(n, 0, 1); // one way to choose nothing
            for (int k = 1; k < n; k++) {
                // Choose k of n: either the last item is left out (k of the n - 1 others) or it is taken (k - 1 of them).
                int left = triangle.get(n - 1, k - 1);
                int right = triangle.get(n - 1, k);
                triangle.set(n, k, left + right);
            }
            if (n > 0) {
                triangle.set(n, n, 1); // one way to choose everything
            }
        }
        return triangle;
    }

    /** Add up each row into a table beside the triangle: row n sums to 2^n. */
    public static List<Integer> rowSums(TracedGrid triangle, Tracer t) {
        int rows = triangle.rows();
        TracedGrid sums = t.table("row sums", labels(rows), List.of("sum"));
        List<Integer> totals = new ArrayList<>();
        for (int n = 0; n < rows; n++) {
            int total = 0;
            for (int k = 0; k <= n; k++) {
                total += triangle.get(n, k);
            }
            sums.set(n, 0, total);
            totals.add(total);
        }
        t.note("Every row sums to a power of two: row " + (rows - 1) + " gives " + totals.get(totals.size() - 1)
                + ", the number of subsets of " + (rows - 1) + " things");
        return totals;
    }

    /** Add column `column` from its first entry down to row `last`; the total is the entry below and to the right. */
    public static int hockeyStick(TracedGrid triangle, int column, int last, Tracer t) {
        int total = 0;
        for (int n = column; n <= last; n++) {
            triangle.mark(n, column, "path");
            total += triangle.get(n, column);
            t.set("total", total);
        }
        triangle.mark(last + 1, column + 1, "target");
        int below = triangle.get(last + 1, column + 1);
        t.note("C(" + column + ", " + column + ") + … + C(" + last + ", " + column + ") = " + total + " = C(" + (last + 1)
                + ", " + (column + 1) + "): the hockey stick");
        return below;
    }

    /** Add the entries on each shallow diagonal, n + k = d, going up and to the right: the totals are Fibonacci numbers. */
    public static List<Integer> shallowDiagonals(TracedGrid triangle, Tracer t) {
        int rows = triangle.rows();
        TracedGrid sums = t.table("diagonal sums", labels(rows), List.of("sum"));
        List<Integer> totals = new ArrayList<>();
        for (int d = 0; d < rows; d++) {
            int total = 0;
            for (int k = 0; k <= d / 2; k++) { // row d - k, column k: below the end of the row while k <= d - k
                triangle.mark(d - k, k, "active");
                total += triangle.get(d - k, k);
            }
            sums.set(d, 0, total);
            totals.add(total);
            for (int k = 0; k <= d / 2; k++) {
                triangle.mark(d - k, k, "idle");
            }
        }
        t.note("Each diagonal sum is the sum of the two before it: "
                + totals.stream().map(String::valueOf).collect(Collectors.joining(", ")));
        return totals;
    }

    /** Mark the odd entries. Taken modulo 2, the triangle draws Sierpiński's triangle. */
    public static int oddEntries(TracedGrid triangle, Tracer t) {
        int count = 0;
        for (int n = 0; n < triangle.rows(); n++) {
            for (int k = 0; k <= n; k++) {
                if (triangle.value(n, k) % 2 == 1) { // every entry was just written: look without reading it again
                    triangle.mark(n, k, "done");
                    count++;
                }
            }
        }
        t.note(count + " of the entries are odd: modulo 2, each row is the one above added to itself shifted by one");
        return count;
    }

    public static void run(Json input, Tracer t) {
        TracedGrid triangle = build(input.get("rows").asInt(), t);
        switch (input.get("show").asString()) {
            case "row-sums" -> rowSums(triangle, t);
            case "hockey-stick" -> hockeyStick(triangle, input.get("column").asInt(), input.get("last").asInt(), t);
            case "diagonals" -> shallowDiagonals(triangle, t);
            default -> oddEntries(triangle, t);
        }
    }
}
