// Wave function collapse: fill a grid with tiles so that every pair of neighbours is allowed by the rules.
//
// Every cell starts with every tile possible; the grid shows how many are left. Repeatedly collapse the
// undecided cell with the fewest possibilities (ties broken at random) to one tile, chosen at random in
// proportion to the tile weights, then propagate: a neighbour keeps only the tiles that some remaining tile of
// the changed cell allows next to it, and every cell that loses a tile passes the change on. If a cell is left
// with no tile at all, that is a contradiction: start again.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class WaveFunctionCollapse
{
    private static readonly string[] TileStates = ["tree", "frontier", "done", "rejected", "pivot", "visited"];
    private static readonly (int Dr, int Dc)[] Steps = [(-1, 0), (0, 1), (1, 0), (0, -1)];

    /// <summary>The number of tiles in a set of options (one bit per tile).</summary>
    private static int Count(int options)
    {
        int k = 0;
        while (options != 0)
        {
            k += options & 1;
            options >>= 1;
        }
        return k;
    }

    /// <summary>The highest tile in a set of options: the only one, for a decided cell.</summary>
    private static int Highest(int options)
    {
        int tile = -1;
        while (options != 0)
        {
            tile++;
            options >>= 1;
        }
        return tile;
    }

    /// <summary>One of the options, at random in proportion to its weight.</summary>
    private static int Choose(int options, int[] weights, Prng prng)
    {
        int total = 0;
        for (int tile = 0; tile < weights.Length; tile++)
        {
            if ((options >> tile & 1) != 0)
            {
                total += weights[tile];
            }
        }
        int x = prng.NextInt(total);
        for (int tile = 0; tile < weights.Length; tile++)
        {
            if ((options >> tile & 1) != 0)
            {
                if (x < weights[tile])
                {
                    return tile;
                }
                x -= weights[tile];
            }
        }
        throw new InvalidOperationException("unreachable");
    }

    /// <summary>An undecided cell with the fewest options, at random among the ties; null when every cell is decided.</summary>
    private static (int R, int C)? Lowest(int[,] possible, Prng prng)
    {
        int best = 0;
        var ties = new List<(int R, int C)>();
        for (int r = 0; r < possible.GetLength(0); r++)
        {
            for (int c = 0; c < possible.GetLength(1); c++)
            {
                int k = Count(possible[r, c]);
                if (k > 1 && (ties.Count == 0 || k < best))
                {
                    best = k;
                    ties = [(r, c)];
                }
                else if (k > 1 && k == best)
                {
                    ties.Add((r, c));
                }
            }
        }
        return ties.Count > 0 ? ties[prng.NextInt(ties.Count)] : null;
    }

    /// <summary>Write the number of options; a decided cell takes its tile's colour, an empty one the contradiction's.</summary>
    private static void Show(TracedGrid world, int r, int c, int options)
    {
        int k = Count(options);
        world.Set(r, c, k);
        if (k == 1)
        {
            world.Mark(r, c, TileStates[Highest(options)]);
        }
        else if (k == 0)
        {
            world.Mark(r, c, "path");
        }
    }

    /// <summary>Spread the change at (r, c) to its neighbours, and theirs. False on a contradiction.</summary>
    private static bool Propagate(TracedGrid world, int[,] possible, int[] allowed, int r, int c)
    {
        var stack = new Stack<(int R, int C)>();
        stack.Push((r, c));
        while (stack.Count > 0)
        {
            (r, c) = stack.Pop();
            int support = 0; // every tile that some remaining tile of (r, c) allows next to it
            for (int tile = 0; tile < allowed.Length; tile++)
            {
                if ((possible[r, c] >> tile & 1) != 0)
                {
                    support |= allowed[tile];
                }
            }
            foreach (var (dr, dc) in Steps)
            {
                int rr = r + dr;
                int cc = c + dc;
                if (0 <= rr && rr < world.Rows && 0 <= cc && cc < world.Cols)
                {
                    int narrowed = possible[rr, cc] & support;
                    if (narrowed != possible[rr, cc])
                    {
                        possible[rr, cc] = narrowed;
                        Show(world, rr, cc, narrowed);
                        if (narrowed == 0)
                        {
                            return false;
                        }
                        stack.Push((rr, cc));
                    }
                }
            }
        }
        return true;
    }

    /// <summary>Fill the grid; start over after a contradiction. Returns the tile of every cell.</summary>
    public static int[,] Collapse(TracedGrid world, Tracer t, int[] allowed, int[] weights, Prng prng)
    {
        int full = (1 << weights.Length) - 1;
        var possible = new int[world.Rows, world.Cols];
        for (int r = 0; r < world.Rows; r++)
        {
            for (int c = 0; c < world.Cols; c++)
            {
                possible[r, c] = full;
            }
        }
        int attempt = 1;
        t.Set("attempt", attempt);
        while (true)
        {
            var cell = Lowest(possible, prng);
            if (cell is null)
            {
                var result = new int[world.Rows, world.Cols];
                for (int r = 0; r < world.Rows; r++)
                {
                    for (int c = 0; c < world.Cols; c++)
                    {
                        result[r, c] = Highest(possible[r, c]);
                    }
                }
                return result;
            }
            var (row, col) = cell.Value;
            world.Mark(row, col, "active");
            possible[row, col] = 1 << Choose(possible[row, col], weights, prng);
            Show(world, row, col, possible[row, col]);
            if (!Propagate(world, possible, allowed, row, col))
            {
                t.Note("Contradiction: a cell has no tile left. Wave function collapse does not backtrack: clear the grid and start again.");
                for (int r = 0; r < world.Rows; r++)
                {
                    for (int c = 0; c < world.Cols; c++)
                    {
                        if (possible[r, c] != full)
                        {
                            world.Set(r, c, weights.Length);
                            world.Mark(r, c, "idle");
                            possible[r, c] = full;
                        }
                    }
                }
                attempt++;
                t.Set("attempt", attempt);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string[] tiles = input.GetProperty("tiles").EnumerateArray().Select(e => e.GetString()!).ToArray();
        int n = tiles.Length;
        var allowed = new int[n]; // allowed[a]: the tiles that may sit next to tile a, one bit each
        foreach (JsonElement pair in input.GetProperty("neighbours").EnumerateArray())
        {
            int a = Array.IndexOf(tiles, pair[0].GetString());
            int b = Array.IndexOf(tiles, pair[1].GetString());
            allowed[a] |= 1 << b;
            allowed[b] |= 1 << a;
        }
        t.Legend("active", "Collapsing");
        for (int k = 0; k < n; k++)
        {
            t.Legend(TileStates[k], char.ToUpperInvariant(tiles[k][0]) + tiles[k][1..]);
        }
        t.Legend("path", "Contradiction: no tile fits");
        int[][] rules = Enumerable.Range(0, n).Select(a => Enumerable.Range(0, n).Select(b => allowed[a] >> b & 1).ToArray()).ToArray();
        // 1: the two tiles may be neighbours
        t.Grid("rules", JsonSerializer.SerializeToElement(new { values = rules, row_labels = tiles, col_labels = tiles }));
        int rows = input.GetProperty("rows").GetInt32();
        int cols = input.GetProperty("cols").GetInt32();
        int[][] values = Enumerable.Range(0, rows).Select(_ => Enumerable.Repeat(n, cols).ToArray()).ToArray();
        TracedGrid world = t.Grid("world", JsonSerializer.SerializeToElement(new { values }));
        int[] weights = input.GetProperty("weights").EnumerateArray().Select(e => e.GetInt32()).ToArray();
        Collapse(world, t, allowed, weights, new Prng(input.GetProperty("seed").GetUInt64()));
    }
}
