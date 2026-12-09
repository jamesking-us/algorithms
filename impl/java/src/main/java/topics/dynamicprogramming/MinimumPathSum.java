// Minimum path sum: the cheapest way across a grid of costs, moving only right or down.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class MinimumPathSum {
    private MinimumPathSum() {}

    /** The labels 0, 1, ..., count - 1. */
    private static List<String> numbers(int count) {
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            labels.add(String.valueOf(k));
        }
        return labels;
    }

    /** Return the cells, as numbers, of a cheapest path from the top left corner to the bottom right one. */
    public static List<Integer> solve(TracedGrid cost, Tracer t) {
        int rows = cost.rows();
        int cols = cost.cols();
        TracedGrid total = t.table("total", numbers(rows), numbers(cols));
        // total[r][c]: the cost of the cheapest path from the top left corner to (r, c), both ends included

        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                int here = cost.get(r, c);
                if (r == 0 && c == 0) {
                    total.set(r, c, here);
                } else if (r == 0) {
                    int left = total.get(r, c - 1);
                    total.set(r, c, left + here); // the top row is reached only from the left
                } else if (c == 0) {
                    int above = total.get(r - 1, c);
                    total.set(r, c, above + here); // the left column is reached only from above
                } else {
                    int above = total.get(r - 1, c);
                    int left = total.get(r, c - 1);
                    total.set(r, c, Math.min(above, left) + here);
                }
            }
        }
        t.set("cheapest", total.value(rows - 1, cols - 1));

        // Walk back from the bottom right corner, each time to the cheaper of the cells above and to the left.
        List<Integer> path = new ArrayList<>();
        int r = rows - 1;
        int c = cols - 1;
        while (true) {
            total.mark(r, c, "path");
            cost.mark(r, c, "path");
            path.add(cost.cell(r, c));
            if (r == 0 && c == 0) {
                break;
            }
            if (r == 0) {
                c--;
            } else if (c == 0) {
                r--;
            } else if (total.value(r - 1, c) <= total.value(r, c - 1)) {
                r--;
            } else {
                c--;
            }
        }
        Collections.reverse(path);
        return path;
    }

    public static void run(Json input, Tracer t) {
        solve(t.grid("cost", input.get("cost")), t);
    }
}
