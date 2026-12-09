// Maximal square: the largest square of 1s in a 0/1 matrix, from the squares that end one step up and left.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MaximalSquare {
    private MaximalSquare() {}

    /** The side of a largest all-1 square, and the row and column of its bottom-right corner. */
    public record Square(int side, int row, int col) {}

    /** Return a largest square of 1s in the matrix. */
    public static Square solve(TracedGrid matrix, Tracer t) {
        int rows = matrix.rows();
        int cols = matrix.cols();
        List<String> rowLabels = new ArrayList<>();
        List<String> colLabels = new ArrayList<>();
        for (int r = 0; r < rows; r++) {
            rowLabels.add(String.valueOf(r));
        }
        for (int c = 0; c < cols; c++) {
            colLabels.add(String.valueOf(c));
        }
        TracedGrid side = t.table("side", rowLabels, colLabels);
        int best = 0;
        int bestR = -1;
        int bestC = -1;
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (matrix.get(r, c) == 0) {
                    side.set(r, c, 0); // no square can end on a 0
                    continue;
                }
                if (r == 0 || c == 0) {
                    side.set(r, c, 1); // on the top or left edge only the 1 by 1 square fits
                } else {
                    int up = side.get(r - 1, c);
                    int left = side.get(r, c - 1);
                    int diagonal = side.get(r - 1, c - 1);
                    // The square ending here is one bigger than the smallest of the three it overlaps.
                    side.set(r, c, 1 + Math.min(up, Math.min(left, diagonal)));
                }
                if (side.value(r, c) > best) {
                    best = side.value(r, c);
                    bestR = r;
                    bestC = c;
                    t.set("largest side", best);
                }
            }
        }

        if (best == 0) {
            t.note("The matrix holds no 1: there is no square");
            return new Square(0, -1, -1);
        }
        side.mark(bestR, bestC, "done");
        for (int r = bestR - best + 1; r <= bestR; r++) {
            for (int c = bestC - best + 1; c <= bestC; c++) {
                matrix.mark(r, c, "path");
            }
        }
        return new Square(best, bestR, bestC);
    }

    public static void run(Json input, Tracer t) {
        solve(t.grid("matrix", input.get("matrix")), t);
    }
}
