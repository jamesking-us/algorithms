// N-Queens: place n queens on an n-by-n board so that no two attack each other, by backtracking.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public static class NQueens
{
    /// <summary>Return the column of the queen in each row for the first solution found, or an empty list if there is none.</summary>
    public static List<int> Solve(int n, Tracer t)
    {
        var rows = new List<string>();
        var cols = new List<string>();
        for (int k = 0; k < n; k++)
        {
            rows.Add((k + 1).ToString());
            cols.Add(((char)('a' + k)).ToString());
        }
        TracedGrid board = t.Table("board", rows, cols);
        var queens = new List<int>(); // queens[r] is the column of the queen in row r
        if (Place(board, t, queens, 0))
        {
            for (int row = 0; row < n; row++)
            {
                board.Mark(row, queens[row], "done");
            }
        }
        else
        {
            t.Note("Every square of the first row has been tried: the queens do not fit");
        }
        return queens;
    }

    /// <summary>Put a queen in this row and in every row below it. Return false if that cannot be done.</summary>
    private static bool Place(TracedGrid board, Tracer t, List<int> queens, int row)
    {
        t.Enter("place", [("row", row)]);
        int n = board.Rows;
        if (row == n)
        {
            t.Exit();
            return true; // every row has its queen
        }
        for (int col = 0; col < n; col++)
        {
            if (Attacked(queens, row, col))
            {
                board.Mark(row, col, "rejected");
                continue;
            }
            queens.Add(col);
            board.Set(row, col, 1);
            board.Mark(row, col, "active");
            if (Place(board, t, queens, row + 1))
            {
                t.Exit();
                return true;
            }
            queens.RemoveAt(queens.Count - 1); // backtrack: the rows below cannot be completed with a queen here
            board.Set(row, col, 0);
            board.Mark(row, col, "rejected");
        }
        for (int col = 0; col < n; col++)
        {
            board.Mark(row, col, "idle"); // the row is exhausted: wipe it before going back up
        }
        t.Exit();
        return false;
    }

    /// <summary>Does a queen in an earlier row share this square's column or one of its diagonals?</summary>
    private static bool Attacked(List<int> queens, int row, int col)
    {
        for (int r = 0; r < queens.Count; r++)
        {
            if (queens[r] == col || Math.Abs(queens[r] - col) == row - r)
            {
                return true;
            }
        }
        return false;
    }

    public static void Run(JsonElement input, Tracer t) => Solve(input.GetProperty("n").GetInt32(), t);
}
