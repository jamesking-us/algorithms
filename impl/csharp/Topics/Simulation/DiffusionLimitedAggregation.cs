// Diffusion-limited aggregation: random walkers that stick to a growing cluster build a branching tree.
//
// Start with a seed. Release a walker at a random cell on the edge of the grid and let it step to a random
// neighbouring cell until it lands next to the cluster; there it sticks (with some probability; otherwise it
// walks on) and becomes part of the cluster. A walker that steps off the grid is lost. Tips of the cluster catch
// walkers before they can reach the fjords between the branches, so the tips grow fastest.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class DiffusionLimitedAggregation
{
    private static readonly (int Dr, int Dc)[] Steps = [(-1, 0), (0, 1), (1, 0), (0, -1)];

    /// <summary>The cells on the edge of the grid, clockwise from the top left corner.</summary>
    private static List<(int R, int C)> Border(int rows, int cols)
    {
        var cells = new List<(int R, int C)>();
        for (int c = 0; c < cols; c++) cells.Add((0, c));
        for (int r = 1; r < rows; r++) cells.Add((r, cols - 1));
        if (rows > 1)
        {
            for (int c = cols - 2; c >= 0; c--) cells.Add((rows - 1, c));
        }
        if (cols > 1)
        {
            for (int r = rows - 2; r > 0; r--) cells.Add((r, 0));
        }
        return cells;
    }

    /// <summary>Whether a cell next to (r, c) belongs to the cluster.</summary>
    private static bool Touches(bool[,] stuck, int r, int c)
    {
        foreach (var (dr, dc) in Steps)
        {
            int rr = r + dr;
            int cc = c + dc;
            if (0 <= rr && rr < stuck.GetLength(0) && 0 <= cc && cc < stuck.GetLength(1) && stuck[rr, cc])
            {
                return true;
            }
        }
        return false;
    }

    /// <summary>Follow one walker from <paramref name="start"/>. Returns where it stuck and the steps it took, or null if it was lost.</summary>
    private static (int R, int C, int Steps)? Walk(TracedGrid grid, bool[,] stuck, (int R, int C) start, double stickiness,
                                                   Prng prng)
    {
        var (r, c) = start;
        int steps = 0;
        grid.Mark(r, c, "active");
        while (true)
        {
            if (Touches(stuck, r, c) && (stickiness >= 1.0 || prng.NextDouble() < stickiness))
            {
                return (r, c, steps);
            }
            var (dr, dc) = Steps[prng.NextInt(4)];
            steps++;
            if (0 <= r + dr && r + dr < grid.Rows && 0 <= c + dc && c + dc < grid.Cols && stuck[r + dr, c + dc])
            {
                continue; // the cluster is solid: the walker stays where it is
            }
            grid.Mark(r, c, "idle");
            r += dr;
            c += dc;
            if (!(0 <= r && r < grid.Rows && 0 <= c && c < grid.Cols))
            {
                return null;
            }
            grid.Mark(r, c, "active");
        }
    }

    /// <summary>
    /// Grow the cluster from the seeds, releasing walkers from random cells of <paramref name="release"/>, until
    /// <paramref name="particles"/> walkers have stuck or one sticks on a release cell. Only the first
    /// <paramref name="detailed"/> walkers are followed step by step; after that only where each one sticks is shown.
    /// </summary>
    public static bool[,] Aggregate(TracedGrid grid, Tracer t, List<(int R, int C)> seeds, List<(int R, int C)> release,
                                    int particles, double stickiness, int detailed, Prng prng)
    {
        var stuck = new bool[grid.Rows, grid.Cols];
        foreach (var (r, c) in seeds)
        {
            stuck[r, c] = true;
            grid.Mark(r, c, "pivot");
        }
        int released = 0;
        int count = 0;
        while (count < particles)
        {
            if (released == detailed)
            {
                t.Note("From here on only where each walker sticks is shown; the walks themselves are skipped.");
            }
            if (released >= detailed)
            {
                t.Pause();
            }
            released++;
            var end = Walk(grid, stuck, release[prng.NextInt(release.Count)], stickiness, prng);
            if (end is null) // lost off the edge
            {
                t.Set("walkers released", released); // not shown while paused
                t.Resume();
                continue;
            }
            t.Resume();
            t.Set("walkers released", released);
            var (row, col, steps) = end.Value;
            stuck[row, col] = true;
            count++;
            grid.Set(row, col, count);
            grid.Mark(row, col, "done");
            t.Set("stuck", count);
            t.Set("steps", steps);
            if (release.Contains((row, col)))
            {
                t.Note("The cluster has reached the cells where walkers start: from now on they would stick at once. Stop.");
                break;
            }
        }
        return stuck;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Seed");
        t.Legend("done", "Stuck: part of the cluster");
        t.Legend("active", "Walker");
        int rows = input.GetProperty("rows").GetInt32();
        int cols = input.GetProperty("cols").GetInt32();
        TracedGrid grid = t.Grid("world", JsonSerializer.SerializeToElement(
            new { cells = Enumerable.Repeat(new string('.', cols), rows).ToArray() }));
        List<(int R, int C)> seeds;
        List<(int R, int C)> release;
        if (input.GetProperty("seed").GetString() == "centre") // walkers start anywhere on the edge
        {
            seeds = [(rows / 2, cols / 2)];
            release = Border(rows, cols);
        }
        else // the bottom row, like frost growing on a window ledge; walkers start on the top row
        {
            seeds = Enumerable.Range(0, cols).Select(c => (rows - 1, c)).ToList();
            release = Enumerable.Range(0, cols).Select(c => (0, c)).ToList();
        }
        Aggregate(grid, t, seeds, release, input.GetProperty("particles").GetInt32(),
                  input.GetProperty("stickiness").GetDouble(), input.GetProperty("detailed").GetInt32(),
                  new Prng(input.GetProperty("random").GetUInt64()));
    }
}
