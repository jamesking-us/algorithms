// Sudoku solver: fill the empty cells one at a time, backtracking when a cell has no digit left.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public static class SudokuSolver
{
    /// <summary>Fill every empty cell (value 0) of a 4x4 or 9x9 puzzle in place. Return false if it has no solution.</summary>
    public static bool Solve(TracedGrid grid, Tracer t)
    {
        for (int cell = 0; cell < grid.Size; cell++)
        {
            if (grid.Value(grid.Row(cell), grid.Col(cell)) != 0)
            {
                grid.MarkCell(cell, "done"); // a given digit: it never changes
            }
        }
        bool solved = Solve(grid, t, 0);
        if (!solved)
        {
            t.Note("Every digit has been tried in the first empty cell: the puzzle has no solution");
        }
        return solved;
    }

    /// <summary>Fill the empty cells numbered start and above, in reading order.</summary>
    private static bool Solve(TracedGrid grid, Tracer t, int start)
    {
        int cell = NextEmpty(grid, start);
        if (cell == grid.Size)
        {
            return true; // no empty cell is left
        }
        int r = grid.Row(cell);
        int c = grid.Col(cell);
        t.Enter("solve", [("r", r), ("c", c)]);
        grid.Mark(r, c, "active");
        for (int digit = 1; digit <= grid.Rows; digit++)
        {
            if (Allowed(grid, r, c, digit))
            {
                grid.Set(r, c, digit);
                if (Solve(grid, t, cell + 1))
                {
                    grid.Mark(r, c, "done");
                    t.Exit();
                    return true;
                }
                grid.Set(r, c, 0); // backtrack: the cells after this one cannot be filled
            }
        }
        grid.Mark(r, c, "idle");
        t.Exit();
        return false;
    }

    /// <summary>The first empty cell numbered start or above, or the number of cells if there is none.</summary>
    private static int NextEmpty(TracedGrid grid, int start)
    {
        int cell = start;
        while (cell < grid.Size && grid.Value(grid.Row(cell), grid.Col(cell)) != 0)
        {
            cell++;
        }
        return cell;
    }

    /// <summary>Is the digit absent from this cell's row, column and box?</summary>
    private static bool Allowed(TracedGrid grid, int r, int c, int digit)
    {
        int n = grid.Rows;
        int box = n == 4 ? 2 : 3;
        int top = r - r % box;
        int left = c - c % box;
        for (int k = 0; k < n; k++)
        {
            if (grid.Value(r, k) == digit || grid.Value(k, c) == digit)
            {
                return false;
            }
            if (grid.Value(top + k / box, left + k % box) == digit)
            {
                return false;
            }
        }
        return true;
    }

    public static void Run(JsonElement input, Tracer t) => Solve(t.Grid("grid", input.GetProperty("grid")), t);
}
