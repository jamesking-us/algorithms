// A* search on a grid: Dijkstra's algorithm steered by an estimate of the distance to go.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class AStar
{
    /// <summary>The number of steps from a to b if there were no walls: never an overestimate.</summary>
    private static int Manhattan(TracedGrid grid, int a, int b) =>
        Math.Abs(grid.Row(a) - grid.Row(b)) + Math.Abs(grid.Col(a) - grid.Col(b));

    /// <summary>Return the cells of a shortest path from start to goal, or an empty list if there is none.</summary>
    public static List<int> FindPath(TracedGrid grid, Tracer t, int start, int goal)
    {
        int unreached = grid.Size;
        int[] cost = Enumerable.Repeat(unreached, grid.Size).ToArray();
        int[] parent = Enumerable.Repeat(-1, grid.Size).ToArray();
        bool[] done = new bool[grid.Size];
        TracedPriorityQueue openSet = t.PriorityQueue("open", of: "grid");

        grid.MarkCell(goal, "target");
        cost[start] = 0;
        grid.SetCell(start, 0);
        grid.MarkCell(start, "frontier");
        openSet.Push(start, Manhattan(grid, start, goal));

        while (!openSet.IsEmpty)
        {
            int u = openSet.Pop();
            if (done[u])
            {
                continue; // a stale entry: u was expanded earlier at a lower cost
            }
            done[u] = true;
            grid.MarkCell(u, "active");
            if (u == goal)
            {
                break;
            }
            foreach (int v in grid.Neighbors(u))
            {
                int candidate = cost[u] + 1;
                if (candidate < cost[v])
                {
                    cost[v] = candidate;
                    parent[v] = u;
                    grid.SetCell(v, candidate);
                    grid.MarkCell(v, "frontier");
                    openSet.Push(v, candidate + Manhattan(grid, v, goal));
                }
            }
            grid.MarkCell(u, "visited");
        }

        var path = new List<int>();
        if (done[goal])
        {
            int cell = goal;
            while (cell != -1)
            {
                path.Add(cell);
                grid.MarkCell(cell, "path");
                cell = parent[cell];
            }
            path.Reverse();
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
