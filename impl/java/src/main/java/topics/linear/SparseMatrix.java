// Sparse matrix in compressed sparse row (CSR) form: only the nonzero entries are stored, row by
// row, in two arrays, with a third saying where each row starts. Built from (row, column, value)
// triples in any order with a counting pass, it gives a row's entries and a matrix-vector product
// in time proportional to the entries, not to the size of the matrix.
package topics.linear;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * Row r's entries are values[rowStart[r] .. rowStart[r+1]-1], in the columns given by the same
 * slots of {@code columns}. rowStart has one slot more than there are rows; its last slot is the count.
 */
public final class SparseMatrix {
    /** One stored entry: its row, column and value. */
    public record Triple(int r, int c, int v) {}

    /** One entry of a row: its column and value. */
    public record Entry(int column, int value) {}

    private final Tracer t;
    private final int rows;
    private final TracedGrid matrix; // the dense picture of the matrix, for showing which entry is touched
    private final TracedArray rowStart;
    private final TracedArray columns;
    private final TracedArray values;

    public SparseMatrix(Tracer t, int rows, List<Triple> triples, TracedGrid matrix) {
        this.t = t;
        this.rows = rows;
        this.matrix = matrix;
        this.rowStart = t.array("row start", new int[rows + 1]);
        this.columns = t.array("columns", new int[triples.size()]);
        this.values = t.array("values", new int[triples.size()]);
        build(triples);
    }

    /** A counting sort of the triples by row. */
    private void build(List<Triple> triples) {
        // 1. Count the entries in each row, one slot to the right.
        t.note("Count the entries in each row");
        for (Triple triple : triples) {
            int n = rowStart.get(triple.r() + 1);
            rowStart.set(triple.r() + 1, n + 1);
        }
        // 2. Running totals: now rowStart[r] is where row r begins.
        t.note("Add up the counts: each row starts where the rows above it end");
        for (int r = 1; r <= rows; r++) {
            int before = rowStart.get(r - 1);
            int here = rowStart.get(r);
            rowStart.set(r, before + here);
        }
        // 3. Drop each triple into the next free slot of its row, using rowStart[r] as the cursor.
        t.note("Place each entry in the next free slot of its row");
        for (Triple triple : triples) {
            matrix.mark(triple.r(), triple.c(), "active");
            int k = rowStart.get(triple.r());
            columns.set(k, triple.c());
            values.set(k, triple.v());
            rowStart.set(triple.r(), k + 1);
            matrix.mark(triple.r(), triple.c(), "done");
        }
        // 4. Each cursor has moved to where the next row starts: shift them back by one row.
        t.note("Each cursor now points where the next row starts: shift them back by one");
        for (int r = rows; r > 0; r--) {
            int start = rowStart.get(r - 1);
            rowStart.set(r, start);
        }
        rowStart.set(0, 0);
    }

    /** The (column, value) entries of row r, read straight from its slots. */
    public List<Entry> row(int r) {
        int start = rowStart.get(r);
        int end = rowStart.get(r + 1);
        columns.range("row", start, end - 1);
        values.range("row", start, end - 1);
        List<Entry> entries = new ArrayList<>();
        for (int k = start; k < end; k++) {
            int c = columns.get(k);
            int v = values.get(k);
            matrix.mark(r, c, "path");
            entries.add(new Entry(c, v));
        }
        return entries;
    }

    /** y = A x: each row's sum runs over that row's stored entries only. */
    public void multiply(TracedArray x, TracedArray y) {
        for (int r = 0; r < rows; r++) {
            int start = rowStart.get(r);
            int end = rowStart.get(r + 1);
            columns.range("row", start, end - 1);
            values.range("row", start, end - 1);
            int total = 0;
            t.set("sum", total);
            for (int k = start; k < end; k++) {
                int c = columns.get(k);
                int v = values.get(k);
                int xc = x.get(c);
                matrix.mark(r, c, "active");
                total += v * xc;
                t.set("sum", total);
                matrix.mark(r, c, "done");
            }
            y.set(r, total);
        }
        columns.range("row", 0, -1);
        values.range("row", 0, -1);
    }

    public static void run(Json input, Tracer t) {
        int rows = input.get("rows").asInt();
        int cols = input.get("cols").asInt();
        List<Triple> triples = new ArrayList<>();
        for (Json triple : input.get("triples").asList()) {
            triples.add(new Triple(triple.get(0).asInt(), triple.get(1).asInt(), triple.get(2).asInt()));
        }
        String[][] dense = new String[rows][cols];
        for (String[] row : dense) {
            Arrays.fill(row, "null");
        }
        for (Triple triple : triples) {
            dense[triple.r()][triple.c()] = String.valueOf(triple.v());
        }
        List<String> valueRows = new ArrayList<>();
        List<String> rowLabels = new ArrayList<>();
        List<String> colLabels = new ArrayList<>();
        for (int r = 0; r < rows; r++) {
            valueRows.add("[" + String.join(", ", dense[r]) + "]");
            rowLabels.add("\"" + r + "\"");
        }
        for (int c = 0; c < cols; c++) {
            colLabels.add("\"" + c + "\"");
        }
        TracedGrid matrix = t.grid("matrix", Json.parse("{\"values\": [" + String.join(", ", valueRows)
                + "], \"row_labels\": [" + String.join(", ", rowLabels) + "], \"col_labels\": ["
                + String.join(", ", colLabels) + "]}"));
        t.set("entries", triples.size());
        SparseMatrix csr = new SparseMatrix(t, rows, triples, matrix);
        TracedArray x = null;
        TracedArray y = null;
        for (Json operation : input.get("operations").asList()) {
            if (operation.get(0).asString().equals("row")) {
                int r = operation.get(1).asInt();
                List<Entry> entries = csr.row(r);
                if (!entries.isEmpty()) {
                    List<String> parts = new ArrayList<>();
                    for (Entry entry : entries) {
                        parts.add(entry.value() + " in column " + entry.column());
                    }
                    t.note("Row " + r + ": " + String.join(", ", parts));
                } else {
                    t.note("Row " + r + " is empty: it starts where it ends");
                }
            } else {
                if (x == null || y == null) {
                    x = t.array("x", input.get("vector"));
                    y = t.array("y", new int[rows]);
                }
                csr.multiply(x, y);
            }
        }
    }
}
