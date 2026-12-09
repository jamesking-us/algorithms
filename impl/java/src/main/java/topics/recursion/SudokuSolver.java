// Sudoku solver: fill the empty cells one at a time, backtracking when a cell has no digit left.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;

public final class SudokuSolver {
    private SudokuSolver() {}

    /** Fill every empty cell (value 0) of a 4x4 or 9x9 puzzle in place. Return false if it has no solution. */
    public static boolean solve(TracedGrid grid, Tracer t) {
        for (int cell = 0; cell < grid.size(); cell++) {
            if (grid.value(grid.row(cell), grid.col(cell)) != 0) {
                grid.markCell(cell, "done"); // a given digit: it never changes
            }
        }
        boolean solved = solve(grid, t, 0);
        if (!solved) {
            t.note("Every digit has been tried in the first empty cell: the puzzle has no solution");
        }
        return solved;
    }

    /** Fill the empty cells numbered start and above, in reading order. */
    private static boolean solve(TracedGrid grid, Tracer t, int start) {
        int cell = nextEmpty(grid, start);
        if (cell == grid.size()) {
            return true; // no empty cell is left
        }
        int r = grid.row(cell);
        int c = grid.col(cell);
        t.enter("solve", "r", r, "c", c);
        grid.mark(r, c, "active");
        for (int digit = 1; digit <= grid.rows(); digit++) {
            if (allowed(grid, r, c, digit)) {
                grid.set(r, c, digit);
                if (solve(grid, t, cell + 1)) {
                    grid.mark(r, c, "done");
                    t.exit();
                    return true;
                }
                grid.set(r, c, 0); // backtrack: the cells after this one cannot be filled
            }
        }
        grid.mark(r, c, "idle");
        t.exit();
        return false;
    }

    /** The first empty cell numbered start or above, or the number of cells if there is none. */
    private static int nextEmpty(TracedGrid grid, int start) {
        int cell = start;
        while (cell < grid.size() && grid.value(grid.row(cell), grid.col(cell)) != 0) {
            cell++;
        }
        return cell;
    }

    /** Is the digit absent from this cell's row, column and box? */
    private static boolean allowed(TracedGrid grid, int r, int c, int digit) {
        int n = grid.rows();
        int box = n == 4 ? 2 : 3;
        int top = r - r % box;
        int left = c - c % box;
        for (int k = 0; k < n; k++) {
            if (grid.value(r, k) == digit || grid.value(k, c) == digit) {
                return false;
            }
            if (grid.value(top + k / box, left + k % box) == digit) {
                return false;
            }
        }
        return true;
    }

    public static void run(Json input, Tracer t) {
        solve(t.grid("grid", input.get("grid")), t);
    }
}
