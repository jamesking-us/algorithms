// Knight's tour: visit every square once with a knight, always moving to the square with the fewest onward moves.
//
// That rule, Warnsdorff's, almost never meets a dead end. When it does, the search backs up and tries
// the next square in the same order.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

/// <summary>Searches for a tour of an n-by-n board, numbering the squares in the order the knight visits them.</summary>
public sealed class KnightSearch(TracedGrid board, Tracer t)
{
    /// <summary>The eight knight moves, clockwise from two up and one right. Ties between squares are broken in this order.</summary>
    private static readonly (int Dr, int Dc)[] Moves = [(-2, 1), (-1, 2), (1, 2), (2, 1), (2, -1), (1, -2), (-1, -2), (-2, -1)];

    private readonly int _n = board.Rows;
    private readonly bool[,] _visited = new bool[board.Rows, board.Rows];
    private int _backtracks;

    /// <summary>Is (r, c) on the board and not visited yet?</summary>
    private bool Free(int r, int c) => r >= 0 && r < _n && c >= 0 && c < _n && !_visited[r, c];

    /// <summary>How many free squares a knight standing on (r, c) could jump to.</summary>
    private int Onward(int r, int c)
    {
        int count = 0;
        foreach (var (dr, dc) in Moves)
        {
            if (Free(r + dr, c + dc))
            {
                count++;
            }
        }
        return count;
    }

    /// <summary>The knight makes its move-th jump to (r, c). Complete the tour from there, or return false.</summary>
    public bool Visit(int r, int c, int move)
    {
        _visited[r, c] = true;
        board.Set(r, c, move);
        if (move == _n * _n)
        {
            board.Mark(r, c, "path"); // the last square: every square has its number
            return true;
        }
        board.Mark(r, c, "active");

        // Warnsdorff's rule: look at every free square in reach and count its onward moves.
        var candidates = new List<(int Degree, int R, int C)>(); // in the order of Moves
        foreach (var (dr, dc) in Moves)
        {
            if (Free(r + dr, c + dc))
            {
                int degree = Onward(r + dr, c + dc);
                board.Set(r + dr, c + dc, degree); // shown on the empty square until the choice is made
                candidates.Add((degree, r + dr, c + dc));
            }
        }
        // Fewest onward moves first; OrderBy is stable, so ties keep the order of Moves.
        candidates = candidates.OrderBy(candidate => candidate.Degree).ToList();
        foreach (var (_, nr, nc) in candidates)
        {
            board.Clear(nr, nc);
        }
        if (candidates.Count == 0)
        {
            board.Mark(r, c, "rejected"); // a dead end before the board is full
        }

        foreach (var (_, nr, nc) in candidates)
        {
            board.Mark(r, c, "visited");
            if (Visit(nr, nc, move + 1))
            {
                return true;
            }
            _backtracks++; // back here: try the next square in the same order
            t.Set("backtracks", _backtracks);
            board.Mark(r, c, "active");
        }

        // Every square in reach led to a dead end: take this jump back.
        _visited[r, c] = false;
        board.Clear(r, c);
        board.Mark(r, c, "idle");
        return false;
    }
}

public static class KnightsTour
{
    /// <summary>Look for a tour of the board starting at (row, col). The board's cells end up holding the move numbers.</summary>
    public static bool Find(TracedGrid board, Tracer t, int row, int col)
    {
        var tour = new KnightSearch(board, t);
        bool found = tour.Visit(row, col, 1);
        if (found)
        {
            board.Mark(row, col, "path");
        }
        else
        {
            t.Note("Every order has been tried: there is no tour from this square");
        }
        return found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int n = input.GetProperty("n").GetInt32();
        var rows = new List<string>();
        var cols = new List<string>();
        for (int k = 0; k < n; k++)
        {
            rows.Add((n - k).ToString());
            cols.Add(((char)('a' + k)).ToString());
        }
        TracedGrid board = t.Table("board", rows, cols);
        t.Legend("active", "Knight");
        t.Legend("visited", "Visited");
        t.Legend("rejected", "Dead end");
        t.Legend("path", "First and last square");
        JsonElement start = input.GetProperty("start");
        Find(board, t, start[0].GetInt32(), start[1].GetInt32());
    }
}
