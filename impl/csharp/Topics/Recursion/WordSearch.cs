// Word search: find a word in a grid of letters along a path of neighbouring cells, using no cell twice.
//
// Depth-first search with backtracking: mark a cell while it is on the path, unmark it on the way back.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

/// <summary>rows[r] is row r of the grid, one letter per cell.</summary>
public sealed class WordSearch(List<TracedText> rows, TracedText word, Tracer t)
{
    // Up, right, down, left: the order every grid in this project uses.
    private static readonly (int Dr, int Dc)[] Steps = [(-1, 0), (0, 1), (1, 0), (0, -1)];

    private readonly bool[,] _onPath = new bool[rows.Count, rows[0].Length];
    private readonly List<(int Row, int Col)> _path = [];

    /// <summary>Try every cell as the start. Return the cells of the first path that spells the word, or an empty list.</summary>
    public List<(int Row, int Col)> Find()
    {
        for (int r = 0; r < rows.Count; r++)
        {
            for (int c = 0; c < rows[r].Length; c++)
            {
                if (Search(r, c, 0)) return _path;
            }
        }
        return [];
    }

    /// <summary>Can the path go on from cell (r, c) and spell the word from letter i on?</summary>
    private bool Search(int r, int c, int i)
    {
        if (!rows[r].Equal(c, word, i)) return false;
        t.Enter("search", [("row", r), ("col", c), ("i", i)]);
        _onPath[r, c] = true; // mark: this cell is in use
        _path.Add((r, c));
        rows[r].Mark(c, "path");
        word.Mark(i, "path");
        if (i + 1 == word.Length)
        {
            t.Exit();
            return true;
        }
        foreach (var (dr, dc) in Steps)
        {
            int nr = r + dr, nc = c + dc;
            if (nr >= 0 && nr < rows.Count && nc >= 0 && nc < rows[nr].Length && !_onPath[nr, nc])
            {
                if (Search(nr, nc, i + 1))
                {
                    t.Exit();
                    return true;
                }
            }
        }
        _onPath[r, c] = false; // unmark: a different path may use this cell
        _path.RemoveAt(_path.Count - 1);
        rows[r].Mark(c, "idle");
        word.Mark(i, "idle");
        t.Exit();
        return false;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "On the path");
        var grid = input.GetProperty("grid").EnumerateArray().Select(row => row.GetString()!).ToList();
        var rows = new List<TracedText>();
        for (int r = 0; r < grid.Count; r++)
        {
            rows.Add(t.Text($"row {r}", grid[r]));
        }
        for (int r = 1; r < rows.Count; r++)
        {
            rows[r].Align(rows[0], 0); // draw the rows one under another, as a grid
        }
        string text = input.GetProperty("word").GetString()!;
        TracedText word = t.Text("word", text);
        if (new WordSearch(rows, word, t).Find().Count == 0)
        {
            t.Note($"No path of neighbouring cells spells {text}");
        }
    }
}
