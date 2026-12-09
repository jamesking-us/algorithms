// Theta*: A* on a grid whose paths may run at any angle, because a cell may take its parent's parent as its own when it can see it.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class ThetaStar
{
    // The four straight steps, then the diagonals.
    private static readonly (int Dr, int Dc)[] Steps = [(-1, 0), (0, 1), (1, 0), (0, -1), (-1, 1), (1, 1), (1, -1), (-1, -1)];

    /// <summary>
    /// The square root by Newton's iteration.
    /// Lengths along a line at any angle need real square roots. Newton's iteration is written out, with a fixed
    /// number of steps, so that all four languages of this site compute exactly the same numbers. In your own code,
    /// call the library's sqrt.
    /// </summary>
    public static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int i = 0; i < 40; i++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /// <summary>The straight-line distance between the centres of two cells.</summary>
    private static double Distance(TracedGrid grid, int a, int b)
    {
        int dr = grid.Row(a) - grid.Row(b);
        int dc = grid.Col(a) - grid.Col(b);
        return SquareRoot(dr * dr + dc * dc);
    }

    private static bool IsOpen(TracedGrid grid, int r, int c) =>
        r >= 0 && r < grid.Rows && c >= 0 && c < grid.Cols && !grid.IsWall(r, c);

    /// <summary>A step to one of the eight neighbours. A diagonal step may not cut a corner: both cells beside it must be open.</summary>
    private static bool CanStep(TracedGrid grid, int r, int c, int dr, int dc) =>
        IsOpen(grid, r + dr, c + dc) && IsOpen(grid, r + dr, c) && IsOpen(grid, r, c + dc);

    /// <summary>
    /// The cells that the straight segment from the centre of a to the centre of b passes through, after a.
    /// Only whole numbers are used. `error` says which grid line the segment crosses next: a line between columns if
    /// it is positive, a line between rows if it is negative, and a corner of four cells if it is zero. At a corner
    /// the segment also touches the two cells beside it; with `corners` they are included.
    /// </summary>
    private static List<int> LineCells(TracedGrid grid, int a, int b, bool corners)
    {
        int r = grid.Row(a), c = grid.Col(a);
        int rEnd = grid.Row(b), cEnd = grid.Col(b);
        int rows = Math.Abs(rEnd - r), cols = Math.Abs(cEnd - c);
        int stepR = rEnd > r ? 1 : -1;
        int stepC = cEnd > c ? 1 : -1;
        int error = cols - rows;
        var cells = new List<int>();
        while (r != rEnd || c != cEnd)
        {
            if (error > 0)
            {
                c += stepC;
                error -= 2 * rows;
            }
            else if (error < 0)
            {
                r += stepR;
                error += 2 * cols;
            }
            else
            {
                if (corners)
                {
                    cells.Add(grid.Cell(r, c + stepC));
                    cells.Add(grid.Cell(r + stepR, c));
                }
                r += stepR;
                c += stepC;
                error += 2 * cols - 2 * rows;
            }
            cells.Add(grid.Cell(r, c));
        }
        return cells;
    }

    /// <summary>Whether the segment between the centres of a and b touches no wall.</summary>
    private static bool LineOfSight(TracedGrid grid, int a, int b)
    {
        foreach (int cell in LineCells(grid, a, b, true))
        {
            if (grid.IsWall(grid.Row(cell), grid.Col(cell)))
            {
                return false;
            }
        }
        return true;
    }

    /// <summary>Return the turning points of a short any-angle path from start to goal, or an empty list if there is none.</summary>
    public static List<int> FindPath(TracedGrid grid, Tracer t, int start, int goal)
    {
        double[] cost = new double[grid.Size];
        int[] parent = Enumerable.Repeat(-1, grid.Size).ToArray();
        bool[] done = new bool[grid.Size];
        TracedPriorityQueue openSet = t.PriorityQueue("open", of: "grid");
        bool explained = false;
        int expanded = 0;

        grid.MarkCell(goal, "target");
        parent[start] = start;
        grid.SetReal(grid.Row(start), grid.Col(start), 0.0);
        grid.MarkCell(start, "frontier");
        openSet.Push(start, Distance(grid, start, goal));

        while (!openSet.IsEmpty)
        {
            int u = openSet.Pop();
            if (done[u])
            {
                continue; // a stale entry: u was expanded earlier at a lower cost
            }
            done[u] = true;
            expanded++;
            t.Set("expanded", expanded);
            grid.MarkCell(u, "active");
            if (u == goal)
            {
                break;
            }
            int r = grid.Row(u), c = grid.Col(u);
            foreach ((int dr, int dc) in Steps)
            {
                if (!CanStep(grid, r, c, dr, dc))
                {
                    continue;
                }
                int v = grid.Cell(r + dr, c + dc);
                if (done[v])
                {
                    continue;
                }
                int p = parent[u];
                int via;
                double candidate;
                if (LineOfSight(grid, p, v))
                {
                    via = p; // straight from u's parent, skipping u
                    candidate = cost[p] + Distance(grid, p, v);
                }
                else
                {
                    via = u; // one step from u, as in A*
                    candidate = cost[u] + Distance(grid, u, v);
                }
                if (parent[v] == -1 || candidate < cost[v])
                {
                    cost[v] = candidate;
                    parent[v] = via;
                    grid.SetReal(r + dr, c + dc, candidate);
                    grid.MarkCell(v, "frontier");
                    openSet.Push(v, candidate + Distance(grid, v, goal));
                    if (via != u && !explained)
                    {
                        explained = true;
                        t.Note($"({r + dr}, {c + dc}) can see ({grid.Row(via)}, {grid.Col(via)}), the parent of ({r}, {c}): " +
                               "its cost is measured along the straight line from there");
                    }
                }
            }
            grid.MarkCell(u, "visited");
        }

        if (!done[goal])
        {
            t.Note("The open set is empty: there is no route to the goal");
            return [];
        }
        var points = new List<int> { goal };
        while (points[^1] != start)
        {
            points.Add(parent[points[^1]]);
        }
        points.Reverse();
        for (int k = 1; k < points.Count; k++)
        {
            foreach (int cell in LineCells(grid, points[k - 1], points[k], false))
            {
                grid.MarkCell(cell, "path");
            }
        }
        foreach (int point in points)
        {
            grid.MarkCell(point, "pivot");
        }
        t.Set("Theta* length", cost[goal]);
        return points;
    }

    /// <summary>Plain A* with the same eight steps and the same estimate: its path, its length and how many cells it expanded.</summary>
    private static (List<int> Path, double Length, int Expanded) AStar(TracedGrid grid, Tracer t, int start, int goal)
    {
        double[] cost = new double[grid.Size];
        int[] parent = Enumerable.Repeat(-1, grid.Size).ToArray();
        bool[] done = new bool[grid.Size];
        TracedPriorityQueue queue = t.PriorityQueue("a-star queue");
        parent[start] = start;
        queue.Push(start, Distance(grid, start, goal));
        int expanded = 0;
        while (!queue.IsEmpty)
        {
            int u = queue.Pop();
            if (done[u])
            {
                continue;
            }
            done[u] = true;
            expanded++;
            if (u == goal)
            {
                break;
            }
            int r = grid.Row(u), c = grid.Col(u);
            foreach ((int dr, int dc) in Steps)
            {
                if (CanStep(grid, r, c, dr, dc))
                {
                    int v = grid.Cell(r + dr, c + dc);
                    double candidate = cost[u] + Distance(grid, u, v);
                    if (parent[v] == -1 || candidate < cost[v])
                    {
                        cost[v] = candidate;
                        parent[v] = u;
                        queue.Push(v, candidate + Distance(grid, v, goal));
                    }
                }
            }
        }
        if (!done[goal])
        {
            return ([], 0.0, expanded);
        }
        var path = new List<int> { goal };
        while (path[^1] != start)
        {
            path.Add(parent[path[^1]]);
        }
        path.Reverse();
        return (path, cost[goal], expanded);
    }

    /// <summary>Run A* without recording it, and draw its path on a second copy of the map.</summary>
    private static void Compare(TracedGrid grid, TracedGrid aStarGrid, Tracer t, int start, int goal)
    {
        t.Pause();
        (List<int> path, double length, int expanded) = AStar(grid, t, start, goal);
        t.Resume();
        aStarGrid.MarkCell(goal, "target");
        foreach (int cell in path)
        {
            aStarGrid.MarkCell(cell, "path");
        }
        t.Set("A* length", length);
        t.Note($"A* with the same eight steps can only turn at 45 or 90 degrees. It expanded {expanded} cells");
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Turning point");
        TracedGrid grid = t.Grid("map", input.GetProperty("grid"));
        JsonElement s = input.GetProperty("start"), g = input.GetProperty("goal");
        int start = grid.Cell(s[0].GetInt32(), s[1].GetInt32());
        int goal = grid.Cell(g[0].GetInt32(), g[1].GetInt32());
        if (FindPath(grid, t, start, goal).Count > 0)
        {
            Compare(grid, t.Grid("a-star", input.GetProperty("grid")), t, start, goal);
        }
    }
}
