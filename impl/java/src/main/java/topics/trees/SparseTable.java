// A sparse table: the minimum of every block whose length is a power of two, so that the minimum of any range is one comparison of two overlapping blocks.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Range-minimum queries over a fixed array of integers, each answered in O(1).
 *
 * <p>sparse[k][i] is the minimum of the 2^k values that start at i: values[i .. i + 2^k - 1].
 * log[m] is the largest k with 2^k &lt;= m. A range of length m is covered exactly by two
 * blocks of length 2^log[m]: one that starts at its left end and one that ends at its
 * right end. They may overlap, which does not matter for a minimum.
 */
public final class SparseTable {
    private final Tracer t;
    private final int n;
    private final TracedArray values;
    private final TracedArray log;
    private final int levels;
    private final TracedGrid sparse;
    private final List<int[]> marked = new ArrayList<>(); // cells the last query marked

    public SparseTable(Tracer t, int[] values) {
        this.t = t;
        n = values.length;
        this.values = t.array("values", values);
        log = t.array("log", new int[n + 1]);
        levels = buildLog();
        List<String> rows = new ArrayList<>();
        for (int k = 0; k < levels; k++) {
            rows.add("len " + (1 << k));
        }
        List<String> cols = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            cols.add(Integer.toString(i));
        }
        sparse = t.table("sparse", rows, cols);
        t.legend("path", "Block used");
        buildTable();
    }

    /**
     * log[1] = 0, and halving a length takes one off its logarithm: log[m] = log[m / 2] + 1.
     * Returns the number of rows the table needs: one for each block length 1, 2, 4, ... up to n.
     */
    private int buildLog() {
        log.mark(0, "rejected"); // no range has length 0
        t.note("The log table: log[m] is the largest k with 2^k <= m");
        for (int m = 2; m <= n; m++) {
            int half = log.get(m / 2);
            log.set(m, half + 1);
        }
        return log.peek(n) + 1;
    }

    /** Row 0 is the values. Each block of row k is two neighbouring blocks of row k - 1. */
    private void buildTable() {
        t.note("Row len 1: a block of one value is its own minimum");
        for (int i = 0; i < n; i++) {
            sparse.set(0, i, values.get(i));
        }
        for (int k = 1; k < levels; k++) {
            int width = 1 << k;
            int half = width / 2;
            t.note("Row len " + width + ": the smaller of two blocks of length " + half + " from the row above");
            for (int i = 0; i + width <= n; i++) {
                values.range("block", i, i + width - 1);
                int left = sparse.get(k - 1, i);
                int right = sparse.get(k - 1, i + half);
                sparse.set(k, i, Math.min(left, right));
            }
        }
        values.range("block", 0, -1);
    }

    /** The minimum of values[lo..hi], both ends included: two table reads, whatever the length. */
    public int rangeMin(int lo, int hi) {
        clearMarks();
        int length = hi - lo + 1;
        values.range("query", lo, hi);
        int k = log.get(length);
        int width = 1 << k;
        t.note("Length " + length + ": log[" + length + "] = " + k + ", so two blocks of length " + width
            + ", one from " + lo + " and one ending at " + hi);
        values.range("left", lo, lo + width - 1);
        values.range("right", hi - width + 1, hi);
        int left = sparse.get(k, lo);
        mark(k, lo);
        int right = sparse.get(k, hi - width + 1);
        mark(k, hi - width + 1);
        int smallest = Math.min(left, right);
        t.set("min", smallest);
        return smallest;
    }

    private void mark(int k, int i) {
        sparse.mark(k, i, "path");
        marked.add(new int[] {k, i});
    }

    /** Remove the marks the previous query left on the table. */
    private void clearMarks() {
        for (int[] cell : marked) {
            sparse.mark(cell[0], cell[1], "idle");
        }
        marked.clear();
    }

    public static void run(Json input, Tracer t) {
        SparseTable table = new SparseTable(t, input.get("values").asIntArray());
        for (Json query : input.get("queries").asList()) {
            table.rangeMin(query.get(0).asInt(), query.get(1).asInt());
        }
    }
}
