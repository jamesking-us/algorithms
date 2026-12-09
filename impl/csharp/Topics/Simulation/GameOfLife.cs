// Conway's Game of Life: every cell lives or dies by counting its eight neighbours, all at once.
//
// A live cell with two or three live neighbours survives; a dead cell with exactly three comes
// alive; every other cell is dead in the next generation. Each generation is computed from a copy
// of the one before, so no cell sees a neighbour that has already changed.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class GameOfLife
{
    private static readonly (int Dr, int Dc)[] Offsets =
        [(-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1)];

    /// <summary>How many of the eight cells around (r, c) are alive. With <paramref name="wrap"/> the board is a torus.</summary>
    private static int LiveNeighbours(bool[,] alive, int r, int c, bool wrap)
    {
        int rows = alive.GetLength(0), cols = alive.GetLength(1);
        int count = 0;
        foreach (var (dr, dc) in Offsets)
        {
            int nr = r + dr, nc = c + dc;
            if (wrap)
            {
                nr = (nr + rows) % rows;
                nc = (nc + cols) % cols;
            }
            else if (nr < 0 || nr >= rows || nc < 0 || nc >= cols)
            {
                continue; // off the edge of a bounded board: always dead
            }
            if (alive[nr, nc])
            {
                count++;
            }
        }
        return count;
    }

    /// <summary>One generation. Returns the new board; <paramref name="alive"/> is the old one and is only read.</summary>
    public static bool[,] Step(TracedGrid board, bool[,] alive, bool wrap)
    {
        int rows = alive.GetLength(0), cols = alive.GetLength(1);
        var after = new bool[rows, cols];
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                int n = LiveNeighbours(alive, r, c, wrap);
                after[r, c] = n == 3 || (alive[r, c] && n == 2);
                if (after[r, c] && !alive[r, c])
                {
                    board.Mark(r, c, "frontier"); // will be born
                }
                else if (alive[r, c] && !after[r, c])
                {
                    board.Mark(r, c, "rejected"); // will die
                }
            }
        }
        // Only now, with every decision taken, does the board change.
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                if (after[r, c] && !alive[r, c])
                {
                    board.Mark(r, c, "done");
                }
                else if (alive[r, c] && !after[r, c])
                {
                    board.Mark(r, c, "idle");
                }
            }
        }
        return after;
    }

    private static int Population(bool[,] alive) => alive.Cast<bool>().Count(live => live);

    private static bool Same(bool[,] a, bool[,] b) => a.Cast<bool>().SequenceEqual(b.Cast<bool>());

    /// <summary>Run until <paramref name="generations"/> have passed or the board stops changing. Returns the generation reached.</summary>
    public static int Simulate(TracedGrid board, TracedPlot chart, Tracer t, bool[,] alive, bool wrap, int generations)
    {
        for (int r = 0; r < board.Rows; r++)
        {
            for (int c = 0; c < board.Cols; c++)
            {
                if (alive[r, c])
                {
                    board.Mark(r, c, "done");
                }
            }
        }
        int generation = 0;
        t.Set("generation", generation);
        t.Set("population", Population(alive));
        chart.Add("population", generation, Population(alive));
        while (generation < generations)
        {
            bool[,] after = Step(board, alive, wrap);
            generation++;
            t.Set("generation", generation);
            t.Set("population", Population(after));
            chart.Add("population", generation, Population(after));
            if (Same(after, alive))
            {
                t.Note("Nothing changed: the board has settled into a still life.");
                return generation;
            }
            alive = after;
        }
        return generation;
    }

    /// <summary>The cells drawn as O in the input, or, given a seed, a random soup in which each cell is alive with the given chance.</summary>
    private static bool[,] StartingBoard(JsonElement input, int rows, int cols)
    {
        var alive = new bool[rows, cols];
        if (input.TryGetProperty("seed", out JsonElement seed))
        {
            var prng = new Prng(seed.GetUInt64());
            int percent = input.GetProperty("percent").GetInt32();
            for (int r = 0; r < rows; r++)
            {
                for (int c = 0; c < cols; c++)
                {
                    alive[r, c] = prng.NextInt(100) < percent;
                }
            }
            return alive;
        }
        JsonElement cells = input.GetProperty("board").GetProperty("cells");
        for (int r = 0; r < rows; r++)
        {
            string line = cells[r].GetString()!;
            for (int c = 0; c < cols; c++)
            {
                alive[r, c] = line[c] == 'O';
            }
        }
        return alive;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Alive");
        t.Legend("frontier", "Being born");
        t.Legend("rejected", "Dying");
        TracedGrid board = t.Grid("board", input.GetProperty("board"));
        TracedPlot chart = t.Plot("population", ["population"], "generation", "cells alive");
        bool[,] alive = StartingBoard(input, board.Rows, board.Cols);
        Simulate(board, chart, t, alive, input.GetProperty("wrap").GetBoolean(), input.GetProperty("generations").GetInt32());
    }
}
