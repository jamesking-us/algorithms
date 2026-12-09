// Value iteration: find how much every cell of a grid world is worth by repeating one local update.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class ValueIteration
{
    /// <summary>A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers.</summary>
    private static int Hundredths(double value)
    {
        if (value < 0)
        {
            return -(int)(-value * 100.0 + 0.5);
        }
        return (int)(value * 100.0 + 0.5);
    }

    /// <summary>Apply the Bellman update once to every cell, in place. Returns the largest change it made.</summary>
    private static double Sweep(TracedGrid world, double[] values, int goal, int pit, double stepReward, double discount)
    {
        double largest = 0.0;
        for (int cell = 0; cell < world.Size; cell++)
        {
            if (cell == goal || cell == pit || world.IsWall(world.Row(cell), world.Col(cell)))
            {
                continue; // the values of the two exits are given, and a wall has none
            }
            world.MarkCell(cell, "active");
            int moves = 0;
            double best = 0.0;
            foreach (int neighbour in world.Neighbors(cell))
            {
                // A move earns the step reward now and the neighbour's value, discounted, from then on.
                double worth = stepReward + discount * values[neighbour];
                if (moves == 0 || worth > best)
                {
                    best = worth;
                }
                moves++;
            }
            if (moves > 0)
            {
                double change = best - values[cell];
                if (change < 0)
                {
                    change = -change;
                }
                if (change > largest)
                {
                    largest = change;
                }
                values[cell] = best;
                world.SetCell(cell, Hundredths(best));
            }
            world.MarkCell(cell, "idle");
        }
        return largest;
    }

    /// <summary>
    /// Return the value of every cell: the best total of discounted rewards that can be collected from it.
    /// Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Moves
    /// always succeed. The first sweep is shown cell by cell, later ones only by their results.
    /// </summary>
    public static double[] Solve(TracedGrid world, int goal, int pit, double stepReward, double discount,
        double tolerance, int maxSweeps, Tracer t)
    {
        TracedPlot chart = t.Plot("change", ["largest change"], "sweep", "largest change");
        double[] values = new double[world.Size];
        values[goal] = 1.0;
        world.SetCell(goal, 100);
        world.MarkCell(goal, "target");
        values[pit] = -1.0;
        world.SetCell(pit, -100);
        world.MarkCell(pit, "rejected");

        int sweeps = 0;
        while (true)
        {
            double[] before = (double[])values.Clone();
            double change = Sweep(world, values, goal, pit, stepReward, discount);
            sweeps++;
            if (sweeps > 1)
            {
                t.Resume();
                for (int cell = 0; cell < world.Size; cell++)
                {
                    if (Hundredths(values[cell]) != Hundredths(before[cell]))
                    {
                        world.SetCell(cell, Hundredths(values[cell])); // what the sweep changed, unrecorded
                    }
                }
            }
            t.Set("sweep", sweeps);
            chart.Add("largest change", sweeps, change);
            if (change < tolerance)
            {
                t.Note($"The largest change is below the tolerance: the values have settled after {sweeps} sweeps");
                break;
            }
            if (sweeps == maxSweeps)
            {
                t.Note($"Stopped at the limit of {maxSweeps} sweeps: the values were still changing");
                break;
            }
            if (sweeps == 1)
            {
                t.Note("Later sweeps repeat exactly these steps. From here on only the result of each sweep is shown");
            }
            t.Pause(); // the next sweep runs, but its steps are not recorded
        }
        return values;
    }

    /// <summary>Follow the best move from the start until the game ends. Returns the cells passed through.</summary>
    public static List<int> GreedyPath(TracedGrid world, double[] values, int start, int goal, int pit, Tracer t)
    {
        List<int> path = [start];
        bool[] onPath = new bool[world.Size];
        int cell = start;
        while (cell != goal && cell != pit)
        {
            onPath[cell] = true;
            world.MarkCell(cell, "path");
            int best = -1;
            foreach (int neighbour in world.Neighbors(cell))
            {
                // Every move earns the same step reward, so the best move is to the most valuable neighbour.
                if (best == -1 || values[neighbour] > values[best])
                {
                    best = neighbour;
                }
            }
            if (best == -1 || onPath[best])
            {
                t.Note("The best moves from the start go round in a circle: nothing makes an exit better than wandering");
                return path;
            }
            cell = best;
            path.Add(cell);
        }
        if (cell == goal)
        {
            t.Note($"The best moves from the start reach the goal in {path.Count - 1} steps");
        }
        else
        {
            t.Note($"The best moves from the start end in the pit after {path.Count - 1} steps: every other way costs more");
        }
        return path;
    }

    private static int CellAt(TracedGrid world, JsonElement position) =>
        world.Cell(position[0].GetInt32(), position[1].GetInt32());

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid world = t.Grid("world", input.GetProperty("world"));
        int start = CellAt(world, input.GetProperty("start"));
        int goal = CellAt(world, input.GetProperty("goal"));
        int pit = CellAt(world, input.GetProperty("pit"));
        double[] values = Solve(world, goal, pit, input.GetProperty("step_reward").GetDouble(),
            input.GetProperty("discount").GetDouble(), input.GetProperty("tolerance").GetDouble(),
            input.GetProperty("max_sweeps").GetInt32(), t);
        GreedyPath(world, values, start, goal, pit, t);
    }
}
