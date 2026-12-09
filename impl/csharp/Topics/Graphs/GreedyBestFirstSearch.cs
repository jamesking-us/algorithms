// Greedy best-first search on a grid: always expand the cell that looks closest to the goal.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class GreedyBestFirstSearch
{
    /// <summary>The number of steps from a to b if there were no walls.</summary>
    private static int Manhattan(TracedGrid grid, int a, int b) =>
        Math.Abs(grid.Row(a) - grid.Row(b)) + Math.Abs(grid.Col(a) - grid.Col(b));

    /// <summary>Return the cells of a path from start to goal, not always a shortest one, or an empty list if there is none.</summary>
    public static List<int> FindPath(TracedGrid grid, Tracer t, int start, int goal)
    {
        int[] parent = Enumerable.Repeat(-1, grid.Size).ToArray();
        bool[] discovered = new bool[grid.Size];
        TracedPriorityQueue openSet = t.PriorityQueue("open", of: "grid");

        grid.MarkCell(goal, "target");
        discovered[start] = true;
        grid.SetCell(start, Manhattan(grid, start, goal));
        grid.MarkCell(start, "frontier");
        openSet.Push(start, Manhattan(grid, start, goal));

        bool reached = false;
        while (!openSet.IsEmpty)
        {
            int u = openSet.Pop();
            grid.MarkCell(u, "active");
            if (u == goal)
            {
                reached = true;
                break;
            }
            foreach (int v in grid.Neighbors(u))
            {
                if (!discovered[v])
                {
                    discovered[v] = true;
                    parent[v] = u; // the first way in is kept, however long it was
                    int estimate = Manhattan(grid, v, goal);
                    grid.SetCell(v, estimate);
                    grid.MarkCell(v, "frontier");
                    openSet.Push(v, estimate);
                }
            }
            grid.MarkCell(u, "visited");
        }

        var path = new List<int>();
        if (reached)
        {
            int cell = goal;
            while (cell != -1)
            {
                path.Add(cell);
                grid.MarkCell(cell, "path");
                cell = parent[cell];
            }
            path.Reverse();
            t.Set("steps", path.Count - 1);
        }
        else
        {
            t.Note("The open set is empty: there is no route to the goal");
        }
        return path;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid grid = t.Grid("grid", input.GetProperty("grid"));
        JsonElement start = input.GetProperty("start"), goal = input.GetProperty("goal");
        FindPath(grid, t, grid.Cell(start[0].GetInt32(), start[1].GetInt32()), grid.Cell(goal[0].GetInt32(), goal[1].GetInt32()));
    }
}
