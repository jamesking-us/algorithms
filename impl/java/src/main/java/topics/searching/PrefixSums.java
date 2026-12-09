// Prefix sums answer range-sum queries in O(1); difference arrays apply range updates in O(1).
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PrefixSums {
    private PrefixSums() {}

    /** prefix[i] becomes values[0] + ... + values[i-1]; prefix[0] is 0. */
    public static void buildPrefix(TracedArray values, TracedArray prefix) {
        prefix.set(0, 0);
        for (int i = 0; i < values.size(); i++) {
            int value = values.get(i);
            int before = prefix.get(i);
            prefix.set(i + 1, before + value);
        }
    }

    /** values[lo] + ... + values[hi], from two entries of the prefix array. */
    public static int rangeSum(TracedArray values, TracedArray prefix, Tracer t, int lo, int hi) {
        values.range("query", lo, hi);
        prefix.pointer("hi + 1", hi + 1);
        prefix.pointer("lo", lo);
        int uptoHi = prefix.get(hi + 1);
        int beforeLo = prefix.get(lo);
        int total = uptoHi - beforeLo;
        t.set("sum", total);
        return total;
    }

    /** Add delta to values[lo .. hi] for each update {lo, hi, delta}, at O(1) per update. */
    public static void applyUpdates(TracedArray values, Tracer t, List<int[]> updates) {
        int n = values.size();
        TracedArray diff = t.array("difference", new int[n + 1]);
        // diff[i] = values[i] - values[i-1]: the values are the prefix sums of diff.
        int previous = 0;
        for (int i = 0; i < n; i++) {
            int value = values.get(i);
            diff.set(i, value - previous);
            previous = value;
        }
        for (int[] update : updates) {
            int lo = update[0];
            int hi = update[1];
            int delta = update[2];
            t.set("delta", delta);
            values.range("update", lo, hi);
            int start = diff.get(lo);
            diff.set(lo, start + delta); // from lo on, everything rises by delta
            int stop = diff.get(hi + 1);
            diff.set(hi + 1, stop - delta); // and from hi + 1 on it falls back
        }
        values.range("update", 1, 0);
        // One pass of prefix sums turns the differences back into values.
        int running = 0;
        for (int i = 0; i < n; i++) {
            int step = diff.get(i);
            running += step;
            values.set(i, running);
        }
    }

    /** prefix[r][c] becomes the sum of the table's top-left r rows by c columns. */
    public static void buildPrefix2d(TracedGrid table, TracedGrid prefix) {
        for (int r = 0; r <= table.rows(); r++) {
            prefix.set(r, 0, 0);
        }
        for (int c = 1; c <= table.cols(); c++) {
            prefix.set(0, c, 0);
        }
        for (int r = 1; r <= table.rows(); r++) {
            for (int c = 1; c <= table.cols(); c++) {
                int cell = table.get(r - 1, c - 1);
                int above = prefix.get(r - 1, c);
                int left = prefix.get(r, c - 1);
                int corner = prefix.get(r - 1, c - 1); // counted twice, in above and in left
                prefix.set(r, c, cell + above + left - corner);
            }
        }
    }

    /** The sum of table[r1 .. r2][c1 .. c2], from four corners of the prefix table. */
    public static int rectangleSum(TracedGrid table, TracedGrid prefix, Tracer t, int[] query) {
        int r1 = query[0];
        int c1 = query[1];
        int r2 = query[2];
        int c2 = query[3];
        for (int r = r1; r <= r2; r++) {
            for (int c = c1; c <= c2; c++) {
                table.mark(r, c, "frontier");
            }
        }
        int whole = prefix.get(r2 + 1, c2 + 1);
        prefix.mark(r2 + 1, c2 + 1, "path");
        int above = prefix.get(r1, c2 + 1);
        prefix.mark(r1, c2 + 1, "rejected");
        int left = prefix.get(r2 + 1, c1);
        prefix.mark(r2 + 1, c1, "rejected");
        int corner = prefix.get(r1, c1);
        prefix.mark(r1, c1, "path"); // subtracted twice, so added back once
        int total = whole - above - left + corner;
        t.set("sum", total);
        return total;
    }

    private static void clearRectangle(TracedGrid table, TracedGrid prefix, int[] query) {
        int r1 = query[0];
        int c1 = query[1];
        int r2 = query[2];
        int c2 = query[3];
        for (int r = r1; r <= r2; r++) {
            for (int c = c1; c <= c2; c++) {
                table.mark(r, c, "idle");
            }
        }
        prefix.mark(r2 + 1, c2 + 1, "idle");
        prefix.mark(r1, c2 + 1, "idle");
        prefix.mark(r2 + 1, c1, "idle");
        prefix.mark(r1, c1, "idle");
    }

    private static List<String> numbered(int count) {
        List<String> labels = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            labels.add(String.valueOf(i));
        }
        return labels;
    }

    private static List<int[]> rows(Json list) {
        List<int[]> rows = new ArrayList<>();
        for (Json row : list.asList()) {
            rows.add(row.asIntArray());
        }
        return rows;
    }

    public static void run(Json input, Tracer t) {
        if (input.has("values")) {
            TracedArray values = t.array("values", input.get("values"));
            List<int[]> queries = rows(input.get("queries"));
            if (!queries.isEmpty()) {
                TracedArray prefix = t.array("prefix", new int[values.size() + 1]);
                buildPrefix(values, prefix);
                for (int[] query : queries) {
                    rangeSum(values, prefix, t, query[0], query[1]);
                }
                values.range("query", 1, 0);
            }
            List<int[]> updates = rows(input.get("updates"));
            if (!updates.isEmpty()) {
                applyUpdates(values, t, updates);
            }
        }
        if (input.has("table")) {
            TracedGrid table = t.grid("table", input.get("table"));
            TracedGrid prefixTable = t.table("prefix", numbered(table.rows() + 1), numbered(table.cols() + 1));
            buildPrefix2d(table, prefixTable);
            List<int[]> rectangles = rows(input.get("rectangles"));
            for (int i = 0; i < rectangles.size(); i++) {
                if (i > 0) {
                    clearRectangle(table, prefixTable, rectangles.get(i - 1));
                }
                rectangleSum(table, prefixTable, t, rectangles.get(i));
            }
        }
    }
}
