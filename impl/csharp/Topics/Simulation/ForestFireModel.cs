// The forest-fire model of Drossel and Schwabl: trees grow, lightning strikes, and fire spreads from tree to tree.
//
// Every cell is empty, a tree or burning, and all cells change at once, each generation computed from the one
// before: a burning cell burns out and is empty; a tree catches fire if a neighbour above, right, below or left
// of it is burning, and otherwise is struck by lightning with the small chance f; an empty cell grows a tree with
// chance p. Fires sweep through whole clusters of trees, so the forest never settles: it grows dense, burns in
// large fires and grows again.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class ForestFireModel
{
    private const int Empty = 0;
    private const int Tree = 1;
    private const int Burning = 2;
    private static readonly (int Dr, int Dc)[] Steps = [(-1, 0), (0, 1), (1, 0), (0, -1)]; // above, right, below, left

    /// <summary>Whether a neighbour of (r, c) above, right, below or left of it is burning.</summary>
    private static bool BurningNeighbour(int[,] cells, int r, int c)
    {
        int rows = cells.GetLength(0), cols = cells.GetLength(1);
        foreach (var (dr, dc) in Steps)
        {
            int nr = r + dr, nc = c + dc;
            if (nr >= 0 && nr < rows && nc >= 0 && nc < cols && cells[nr, nc] == Burning)
            {
                return true;
            }
        }
        return false;
    }

    /// <summary>
    /// One generation. <paramref name="cells"/> is the old forest and is only read; returns the new one. The random
    /// draws are made in reading order: one for every tree with no burning neighbour, one for every empty cell.
    /// </summary>
    public static int[,] NextGeneration(TracedGrid forest, int[,] cells, double grow, double lightning, Prng prng)
    {
        int rows = cells.GetLength(0), cols = cells.GetLength(1);
        var after = (int[,])cells.Clone();
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                if (cells[r, c] == Burning)
                {
                    after[r, c] = Empty;
                    forest.Mark(r, c, "idle");
                }
                else if (cells[r, c] == Tree)
                {
                    if (BurningNeighbour(cells, r, c))
                    {
                        after[r, c] = Burning;
                        forest.Mark(r, c, "path");
                    }
                    else if (prng.NextDouble() < lightning)
                    {
                        after[r, c] = Burning;
                        forest.Mark(r, c, "frontier");
                    }
                }
                else if (prng.NextDouble() < grow)
                {
                    after[r, c] = Tree;
                    forest.Mark(r, c, "done");
                }
            }
        }
        return after;
    }

    private static int Count(int[,] cells, int state)
    {
        int total = 0;
        foreach (int cell in cells)
        {
            if (cell == state) total++;
        }
        return total;
    }

    /// <summary>Run for <paramref name="generations"/> generations, or until nothing burns and nothing can grow or ignite.</summary>
    public static int[,] ForestFire(TracedGrid forest, TracedPlot chart, Tracer t, int[,] cells, double grow,
                                    double lightning, int generations, Prng prng)
    {
        chart.Add("trees", 0, Count(cells, Tree));
        chart.Add("burning", 0, Count(cells, Burning));
        for (int generation = 1; generation <= generations; generation++)
        {
            cells = NextGeneration(forest, cells, grow, lightning, prng);
            t.Set("generation", generation);
            chart.Add("trees", generation, Count(cells, Tree));
            chart.Add("burning", generation, Count(cells, Burning));
            if (Count(cells, Burning) == 0 && grow == 0 && lightning == 0)
            {
                t.Note("Nothing is burning and nothing can grow: the fire is out.");
                break;
            }
        }
        return cells;
    }

    /// <summary>Trees on <c>density</c> percent of the cells, chosen at random, with fires at the cells listed in <c>fires</c>.</summary>
    private static int[,] StartingForest(JsonElement input, Prng prng)
    {
        int rows = input.GetProperty("rows").GetInt32(), cols = input.GetProperty("cols").GetInt32();
        int density = input.GetProperty("density").GetInt32();
        var cells = new int[rows, cols];
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                cells[r, c] = prng.NextInt(100) < density ? Tree : Empty;
            }
        }
        if (input.TryGetProperty("fires", out JsonElement fires))
        {
            foreach (JsonElement fire in fires.EnumerateArray())
            {
                cells[fire[0].GetInt32(), fire[1].GetInt32()] = Burning;
            }
        }
        return cells;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Tree");
        t.Legend("path", "Burning");
        t.Legend("frontier", "Struck by lightning");
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        int[,] cells = StartingForest(input, prng);
        int rows = cells.GetLength(0), cols = cells.GetLength(1);
        TracedGrid forest = t.Grid("forest", JsonSerializer.SerializeToElement(
            new { cells = Enumerable.Repeat(new string('.', cols), rows).ToArray() }));
        for (int r = 0; r < forest.Rows; r++)
        {
            for (int c = 0; c < forest.Cols; c++)
            {
                if (cells[r, c] == Tree)
                {
                    forest.Mark(r, c, "done");
                }
                else if (cells[r, c] == Burning)
                {
                    forest.Mark(r, c, "path");
                }
            }
        }
        TracedPlot chart = t.Plot("forest", ["trees", "burning"], "generation", "cells");
        double grow = input.GetProperty("grow").GetDouble();
        double lightning = input.GetProperty("lightning").GetDouble();
        t.Set("p (grow)", grow);
        t.Set("f (lightning)", lightning);
        ForestFire(forest, chart, t, cells, grow, lightning, input.GetProperty("generations").GetInt32(), prng);
    }
}
