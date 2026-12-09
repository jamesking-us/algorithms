// Hungarian algorithm: give each worker one job at the least total cost, by reducing a cost table until enough zeros line up.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class HungarianAlgorithm {
    private final TracedGrid table;
    private final int n;
    private int[] colOf; // the column matched to each row, or -1
    private int[] rowOf; // the row matched to each column, or -1

    private HungarianAlgorithm(TracedGrid table) {
        this.table = table;
        this.n = table.rows();
    }

    /** Take each row's smallest entry away from the whole row. */
    private void reduceRows() {
        for (int r = 0; r < n; r++) {
            int smallest = table.get(r, 0);
            for (int c = 1; c < n; c++) {
                int value = table.get(r, c);
                smallest = Math.min(smallest, value);
            }
            if (smallest > 0) {
                for (int c = 0; c < n; c++) {
                    table.set(r, c, table.value(r, c) - smallest);
                }
            }
        }
    }

    /** Take each column's smallest entry away from the whole column. */
    private void reduceColumns() {
        for (int c = 0; c < n; c++) {
            int smallest = table.get(0, c);
            for (int r = 1; r < n; r++) {
                int value = table.get(r, c);
                smallest = Math.min(smallest, value);
            }
            if (smallest > 0) {
                for (int r = 0; r < n; r++) {
                    table.set(r, c, table.value(r, c) - smallest);
                }
            }
        }
    }

    /**
     * As many zeros as possible with no two in the same row or column: a largest matching of rows to
     * columns, in colOf and rowOf. Each row in turn looks for a free column, moving earlier rows to
     * other zeros if it must.
     */
    private void matchZeros() {
        colOf = new int[n];
        rowOf = new int[n];
        Arrays.fill(colOf, -1);
        Arrays.fill(rowOf, -1);
        for (int r = 0; r < n; r++) {
            place(r, new boolean[n]);
        }
    }

    private boolean place(int r, boolean[] tried) {
        for (int c = 0; c < n; c++) {
            if (table.value(r, c) == 0 && !tried[c]) {
                tried[c] = true;
                if (rowOf[c] == -1 || place(rowOf[c], tried)) {
                    colOf[r] = c;
                    rowOf[c] = r;
                    return true;
                }
            }
        }
        return false;
    }

    /**
     * The fewest lines through rows and columns that cover every zero (König's construction): returns
     * {covered rows, covered columns}. Start from the rows without a matched zero. From a reached row,
     * every zero leads to its column; from a reached column, its matched zero leads back to a row. The
     * lines are the rows not reached and the columns reached: one line through each matched zero.
     */
    private boolean[][] coverZeros() {
        boolean[] reachedRow = new boolean[n];
        boolean[] reachedCol = new boolean[n];
        List<Integer> work = new ArrayList<>();
        for (int r = 0; r < n; r++) {
            reachedRow[r] = colOf[r] == -1;
            if (reachedRow[r]) {
                work.add(r);
            }
        }
        for (int next = 0; next < work.size(); next++) { // the list grows while it is being read
            int r = work.get(next);
            for (int c = 0; c < n; c++) {
                if (table.value(r, c) == 0 && !reachedCol[c]) {
                    reachedCol[c] = true;
                    int back = rowOf[c]; // never -1: a free column here would extend the matching
                    reachedRow[back] = true;
                    work.add(back);
                }
            }
        }
        boolean[] coveredRow = new boolean[n];
        for (int r = 0; r < n; r++) {
            coveredRow[r] = !reachedRow[r];
        }
        return new boolean[][] {coveredRow, reachedCol};
    }

    /**
     * Return the job given to each worker in a cheapest assignment. `costs` holds what each worker
     * (row) charges for each job (column). `table` starts as a copy of it and is reduced in place: an
     * assignment that is cheapest for one is cheapest for the other.
     */
    public static int[] assign(TracedGrid costs, TracedGrid table, Tracer t) {
        HungarianAlgorithm h = new HungarianAlgorithm(table);
        int n = h.n;
        h.reduceRows();
        h.reduceColumns();

        while (true) {
            h.matchZeros();
            int matched = 0;
            for (int r = 0; r < n; r++) {
                if (h.colOf[r] != -1) {
                    table.mark(r, h.colOf[r], "frontier");
                    matched++;
                }
            }
            t.set("independent zeros", matched);
            if (matched == n) {
                break;
            }

            boolean[][] covered = h.coverZeros();
            boolean[] coveredRow = covered[0];
            boolean[] coveredCol = covered[1];
            t.note(matched + " lines cover every zero, fewer than " + n + ": the zeros cannot yet give everyone a job");
            for (int r = 0; r < n; r++) {
                for (int c = 0; c < n; c++) {
                    if ((coveredRow[r] || coveredCol[c]) && h.colOf[r] != c) {
                        table.mark(r, c, "rejected");
                    }
                }
            }

            int smallest = -1;
            int smallestR = 0;
            int smallestC = 0;
            for (int r = 0; r < n; r++) {
                for (int c = 0; c < n; c++) {
                    if (!coveredRow[r] && !coveredCol[c]) {
                        int value = table.get(r, c);
                        if (smallest == -1 || value < smallest) {
                            smallest = value;
                            smallestR = r;
                            smallestC = c;
                        }
                    }
                }
            }
            table.mark(smallestR, smallestC, "pivot");
            t.set("smallest uncovered", smallest);

            // Take it from every uncovered entry and give it to every entry under two lines.
            for (int r = 0; r < n; r++) {
                for (int c = 0; c < n; c++) {
                    if (!coveredRow[r] && !coveredCol[c]) {
                        table.set(r, c, table.value(r, c) - smallest);
                    } else if (coveredRow[r] && coveredCol[c]) {
                        table.set(r, c, table.value(r, c) + smallest);
                    }
                }
            }
            for (int r = 0; r < n; r++) {
                for (int c = 0; c < n; c++) {
                    if (coveredRow[r] || coveredCol[c] || (r == smallestR && c == smallestC)) {
                        table.mark(r, c, "idle");
                    }
                }
            }
        }

        int total = 0;
        for (int r = 0; r < n; r++) {
            table.mark(r, h.colOf[r], "done");
            costs.mark(r, h.colOf[r], "done");
            total += costs.get(r, h.colOf[r]);
        }
        t.set("total cost", total);
        return h.colOf;
    }

    public static void run(Json input, Tracer t) {
        TracedGrid costs = t.grid("costs", input.get("costs"));
        TracedGrid table = t.grid("reduced", input.get("costs"));
        assign(costs, table, t);
    }
}
