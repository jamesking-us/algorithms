// Bead sort (gravity sort): each value is a row of beads on vertical rods; let the beads fall and read the rows.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BeadSort {
    private BeadSort() {}

    private static final String BEAD = "●";

    /** Sort a, whose values are non-negative and at most the number of rods (beads.cols()). */
    public static void sort(TracedArray a, TracedGrid beads, Tracer t) {
        int n = a.size();
        int rods = beads.cols();
        // Thread the beads: row i holds a[i] beads, pushed against the left.
        t.note("Thread a[i] beads onto row i, one on each of the first a[i] rods");
        boolean[][] held = new boolean[n][rods]; // held[r][c]: is there a bead at row r on rod c?
        for (int i = 0; i < n; i++) {
            int value = a.get(i);
            for (int c = 0; c < value; c++) {
                beads.setText(i, c, BEAD);
                held[i][c] = true;
            }
        }
        // Let the beads fall: on every rod they slide down and pile up at the bottom.
        t.note("Let the beads fall: on each rod they slide down and pile up from the bottom row");
        for (int c = 0; c < rods; c++) {
            t.set("rod", c + 1);
            int count = 0;
            for (int r = 0; r < n; r++) {
                if (held[r][c]) {
                    count++;
                }
            }
            t.set("beads on the rod", count);
            for (int r = 0; r < n; r++) {
                boolean below = r >= n - count; // after the fall the bottom `count` rows of the rod hold a bead
                if (held[r][c] && !below) {
                    beads.clear(r, c);
                } else if (below && !held[r][c]) {
                    beads.setText(r, c, BEAD);
                }
                held[r][c] = below;
            }
        }
        t.set("rod", null);
        t.set("beads on the rod", null);
        // Read the rows from the top: each row now holds the next smallest value.
        t.note("Read the rows from the top: count the beads in each");
        for (int r = 0; r < n; r++) {
            int count = 0;
            while (count < rods && held[r][count]) {
                count++;
            }
            a.set(r, count);
            a.mark(r, "done");
        }
    }

    public static void run(Json input, Tracer t) {
        int[] values = input.get("values").asIntArray();
        int rods = 0;
        for (int v : values) {
            rods = Math.max(rods, v);
        }
        TracedArray a = t.array("a", values);
        List<String> rows = new ArrayList<>();
        for (int i = 0; i < values.length; i++) {
            rows.add(Integer.toString(i));
        }
        List<String> cols = new ArrayList<>();
        for (int c = 0; c < rods; c++) {
            cols.add(Integer.toString(c + 1));
        }
        sort(a, t.table("beads", rows, cols), t);
    }
}
