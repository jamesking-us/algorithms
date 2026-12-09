// N-Queens: place n queens on an n-by-n board so that no two attack each other, by backtracking.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class NQueens {
    private NQueens() {}

    /** Return the column of the queen in each row for the first solution found, or an empty list if there is none. */
    public static List<Integer> solve(int n, Tracer t) {
        List<String> rows = new ArrayList<>();
        List<String> cols = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            rows.add(String.valueOf(k + 1));
            cols.add(String.valueOf((char) ('a' + k)));
        }
        TracedGrid board = t.table("board", rows, cols);
        List<Integer> queens = new ArrayList<>(); // queens.get(r) is the column of the queen in row r
        if (place(board, t, queens, 0)) {
            for (int row = 0; row < n; row++) {
                board.mark(row, queens.get(row), "done");
            }
        } else {
            t.note("Every square of the first row has been tried: the queens do not fit");
        }
        return queens;
    }

    /** Put a queen in this row and in every row below it. Return false if that cannot be done. */
    private static boolean place(TracedGrid board, Tracer t, List<Integer> queens, int row) {
        t.enter("place", "row", row);
        int n = board.rows();
        if (row == n) {
            t.exit();
            return true; // every row has its queen
        }
        for (int col = 0; col < n; col++) {
            if (attacked(queens, row, col)) {
                board.mark(row, col, "rejected");
                continue;
            }
            queens.add(col);
            board.set(row, col, 1);
            board.mark(row, col, "active");
            if (place(board, t, queens, row + 1)) {
                t.exit();
                return true;
            }
            queens.remove(queens.size() - 1); // backtrack: the rows below cannot be completed with a queen here
            board.set(row, col, 0);
            board.mark(row, col, "rejected");
        }
        for (int col = 0; col < n; col++) {
            board.mark(row, col, "idle"); // the row is exhausted: wipe it before going back up
        }
        t.exit();
        return false;
    }

    /** Does a queen in an earlier row share this square's column or one of its diagonals? */
    private static boolean attacked(List<Integer> queens, int row, int col) {
        for (int r = 0; r < queens.size(); r++) {
            if (queens.get(r) == col || Math.abs(queens.get(r) - col) == row - r) {
                return true;
            }
        }
        return false;
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("n").asInt(), t);
    }
}
