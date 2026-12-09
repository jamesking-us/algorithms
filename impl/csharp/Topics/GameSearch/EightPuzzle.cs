// The eight puzzle by A*: slide tiles into order, always expanding the board that looks cheapest to finish from.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public sealed class EightPuzzle
{
    private static readonly int[] Goal = [1, 2, 3, 4, 5, 6, 7, 8, 0]; // 0 is the blank
    private static readonly int[] RowStep = [-1, 0, 1, 0]; // the blank moves up, right, down, left
    private static readonly int[] ColStep = [0, 1, 0, -1];

    private readonly TracedGrid _board;
    private readonly string _heuristic;
    private readonly Tracer _t;
    private readonly int[] _shown = new int[9]; // the tiles the board on screen holds

    public EightPuzzle(TracedGrid board, string heuristic, Tracer t)
    {
        _board = board;
        _heuristic = heuristic;
        _t = t;
        for (int i = 0; i < 9; i++)
        {
            _shown[i] = board.Value(i / 3, i % 3);
        }
    }

    /// <summary>A board as one number, its tiles read row by row: 123456780 is the goal.</summary>
    public static int Encode(int[] tiles)
    {
        int code = 0;
        foreach (int tile in tiles)
        {
            code = code * 10 + tile;
        }
        return code;
    }

    public static int[] Decode(int code)
    {
        var tiles = new int[9];
        for (int i = 8; i >= 0; i--)
        {
            tiles[i] = code % 10;
            code /= 10;
        }
        return tiles;
    }

    /// <summary>A slide never changes whether the number of tile pairs out of order is even, and the goal has none.</summary>
    public static bool Solvable(int[] tiles)
    {
        int inversions = 0;
        for (int i = 0; i < 9; i++)
        {
            for (int j = i + 1; j < 9; j++)
            {
                if (tiles[i] != 0 && tiles[j] != 0 && tiles[i] > tiles[j])
                {
                    inversions++;
                }
            }
        }
        return inversions % 2 == 0;
    }

    /// <summary>How far every tile is from its place, in moves, ignoring that tiles block each other.</summary>
    public static int Manhattan(int[] tiles)
    {
        int total = 0;
        for (int i = 0; i < 9; i++)
        {
            if (tiles[i] != 0)
            {
                int home = tiles[i] - 1;
                total += Math.Abs(i / 3 - home / 3) + Math.Abs(i % 3 - home % 3);
            }
        }
        return total;
    }

    /// <summary>How many tiles are not in their place: each needs at least one move.</summary>
    public static int Misplaced(int[] tiles)
    {
        int count = 0;
        for (int i = 0; i < 9; i++)
        {
            if (tiles[i] != 0 && tiles[i] != Goal[i])
            {
                count++;
            }
        }
        return count;
    }

    private int Estimate(int[] tiles) => _heuristic == "manhattan" ? Manhattan(tiles) : Misplaced(tiles);

    /// <summary>Put a board on screen, changing only the cells that differ.</summary>
    private void Show(int[] tiles)
    {
        for (int i = 0; i < 9; i++)
        {
            if (tiles[i] != _shown[i])
            {
                if (tiles[i] == 0)
                {
                    _board.Clear(i / 3, i % 3);
                }
                else
                {
                    _board.Set(i / 3, i % 3, tiles[i]);
                }
                _shown[i] = tiles[i];
            }
        }
    }

    /// <summary>
    /// A*: expand boards in order of moves made so far plus estimated moves still to make.
    /// Both heuristics never overestimate, so the first time the goal is expanded its path is
    /// as short as possible. Returns the boards from start to goal, as numbers.
    /// </summary>
    public List<int> Search(int[] start)
    {
        TracedPriorityQueue open = _t.PriorityQueue("open");
        var moves = new Dictionary<int, int> { [Encode(start)] = 0 }; // the fewest moves known to reach each board
        var parent = new Dictionary<int, int> { [Encode(start)] = -1 };
        var closed = new HashSet<int>();
        open.Push(Encode(start), Estimate(start));
        int expanded = 0;
        int goal = Encode(Goal);
        while (!open.IsEmpty)
        {
            int code = open.Pop();
            if (!closed.Add(code))
            {
                continue; // an older entry for a board already expanded by a shorter way
            }
            int[] tiles = Decode(code);
            Show(tiles);
            expanded++;
            _t.Set("moves made", moves[code]);
            _t.Set("estimate left", Estimate(tiles));
            _t.Set("expanded", expanded);
            if (code == goal)
            {
                break;
            }
            int blank = Array.IndexOf(tiles, 0);
            for (int k = 0; k < 4; k++)
            {
                int r = blank / 3 + RowStep[k];
                int c = blank % 3 + ColStep[k];
                if (r < 0 || r > 2 || c < 0 || c > 2)
                {
                    continue;
                }
                int[] child = (int[])tiles.Clone();
                child[blank] = child[r * 3 + c];
                child[r * 3 + c] = 0;
                int childCode = Encode(child);
                if (closed.Contains(childCode))
                {
                    continue;
                }
                if (!moves.TryGetValue(childCode, out int known) || moves[code] + 1 < known)
                {
                    moves[childCode] = moves[code] + 1;
                    parent[childCode] = code;
                    open.Push(childCode, moves[childCode] + Estimate(child));
                }
            }
        }
        var path = new List<int> { goal };
        while (parent[path[^1]] != -1)
        {
            path.Add(parent[path[^1]]);
        }
        path.Reverse();
        _t.Note($"Solved in {path.Count - 1} moves after expanding {expanded} boards. Now the moves from the start");
        return path;
    }

    /// <summary>Show the solution one slide at a time, marking each tile that moves.</summary>
    public void Replay(List<int> path)
    {
        Show(Decode(path[0]));
        _t.Set("estimate left", null);
        _t.Set("expanded", null);
        int landed = -1;
        for (int k = 1; k < path.Count; k++)
        {
            if (landed != -1)
            {
                _board.Mark(landed / 3, landed % 3, "idle");
            }
            landed = Array.IndexOf(Decode(path[k - 1]), 0); // the tile slides into where the blank was
            _t.Set("moves made", k);
            Show(Decode(path[k]));
            _board.Mark(landed / 3, landed % 3, "path");
        }
    }

    /// <summary>
    /// Count, on screen, the pairs of tiles out of order when the board is read row by row,
    /// marking the tiles that are part of such a pair. Returns the count.
    /// </summary>
    public static int ShowDisorder(TracedGrid board, int[] tiles, Tracer t)
    {
        int pairs = 0;
        t.Set("pairs out of order", pairs);
        var involved = new bool[9];
        for (int i = 0; i < 9; i++)
        {
            if (tiles[i] == 0)
            {
                continue;
            }
            board.Mark(i / 3, i % 3, "active");
            for (int j = i + 1; j < 9; j++)
            {
                if (tiles[j] != 0 && tiles[i] > tiles[j])
                {
                    pairs++;
                    t.Set("pairs out of order", pairs);
                    involved[i] = true;
                    involved[j] = true;
                    board.Mark(j / 3, j % 3, "rejected");
                }
            }
            board.Mark(i / 3, i % 3, involved[i] ? "rejected" : "visited");
        }
        return pairs;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[][] rows = [.. input.GetProperty("board").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(tile => tile.GetInt32()).ToArray())];
        int[] tiles = [.. rows.SelectMany(row => row)];
        int?[][] values = [.. rows.Select(row => row.Select(tile => tile != 0 ? (int?)tile : null).ToArray())];
        TracedGrid board = t.Grid("board", JsonSerializer.SerializeToElement(new { values }));
        if (!Solvable(tiles))
        {
            int pairs = ShowDisorder(board, tiles, t);
            string counted = pairs == 1 ? "1 pair of tiles is" : $"{pairs} pairs of tiles are";
            t.Note($"{counted} out of order, an odd number. Every slide keeps that number odd or even, and the goal has none: no solution");
            return;
        }
        var puzzle = new EightPuzzle(board, input.GetProperty("heuristic").GetString()!, t);
        List<int> path = puzzle.Search(tiles);
        puzzle.Replay(path);
    }
}
