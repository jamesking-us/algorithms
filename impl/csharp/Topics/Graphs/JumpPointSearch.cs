// Jump point search: A* on a uniform grid that skips over the cells where every best path looks the same.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class JumpPointSearch
{
    private const int Straight = 10, Diagonal = 14; // the cost of one step: 14 is close to 10·√2

    /// <summary>The four straight steps, then the diagonals.</summary>
    private static readonly (int Dr, int Dc)[] Compass =
        [(-1, 0), (0, 1), (1, 0), (0, -1), (-1, 1), (1, 1), (1, -1), (-1, -1)];

    private static string CompassName(int dr, int dc)
    {
        string vertical = new[] { "north", "", "south" }[dr + 1];
        string horizontal = new[] { "west", "", "east" }[dc + 1];
        return vertical + (vertical != "" && horizontal != "" ? "-" : "") + horizontal;
    }

    /// <summary>The cost from a to b if there were no walls: diagonal steps while both coordinates differ, straight ones after.</summary>
    private static int Octile(TracedGrid grid, int a, int b)
    {
        int rows = Math.Abs(grid.Row(a) - grid.Row(b));
        int cols = Math.Abs(grid.Col(a) - grid.Col(b));
        return Straight * Math.Max(rows, cols) + (Diagonal - Straight) * Math.Min(rows, cols);
    }

    private static bool IsOpen(TracedGrid grid, int r, int c) =>
        0 <= r && r < grid.Rows && 0 <= c && c < grid.Cols && !grid.IsWall(r, c);

    /// <summary>
    /// Whether a step from (r, c) in direction (dr, dc) is allowed. A diagonal step may not cut a corner:
    /// both cells it passes between must be open.
    /// </summary>
    private static bool CanStep(TracedGrid grid, int r, int c, int dr, int dc) =>
        IsOpen(grid, r + dr, c + dc) && IsOpen(grid, r + dr, c) && IsOpen(grid, r, c + dc);

    /// <summary>
    /// After a straight step (dr, dc) into (r, c): must the cell beside it, on the given side (1 or -1), be
    /// reached through here? It must if it is open and the cell behind it is a wall: then nothing could step
    /// to it diagonally from the cell we came from.
    /// </summary>
    private static bool Forced(TracedGrid grid, int r, int c, int dr, int dc, int side)
    {
        int besideR = r + side * dc, besideC = c + side * dr;
        return IsOpen(grid, besideR, besideC) && !IsOpen(grid, besideR - dr, besideC - dc);
    }

    /// <summary>One search on one grid, with the cells it has shown so far.</summary>
    private sealed class Search
    {
        private readonly TracedGrid _grid;
        private readonly Tracer _t;
        private readonly int _goal;
        private readonly bool[] _shown; // cells that already have a colour: scanned, queued or the goal
        private readonly bool[] _explained = new bool[2]; // whether a straight and a diagonal jump point have been explained yet

        public Search(TracedGrid grid, Tracer t, int goal)
        {
            _grid = grid;
            _t = t;
            _goal = goal;
            _shown = new bool[grid.Size];
            _shown[goal] = true;
        }

        /// <summary>How many cells the scans have passed over.</summary>
        public int Scanned { get; private set; }

        /// <summary>How many cells have been taken off the queue and expanded.</summary>
        public int Expanded { get; private set; }

        /// <summary>Return the cells of a cheapest path from start to the goal, or an empty list if there is none.</summary>
        public List<int> Run(int start)
        {
            int[] cost = Enumerable.Repeat(-1, _grid.Size).ToArray();
            int[] parent = Enumerable.Repeat(-1, _grid.Size).ToArray();
            bool[] done = new bool[_grid.Size];
            TracedPriorityQueue openSet = _t.PriorityQueue("open", of: "grid");

            _grid.MarkCell(_goal, "target");
            cost[start] = 0;
            _shown[start] = true;
            _grid.SetCell(start, 0);
            _grid.MarkCell(start, "frontier");
            openSet.Push(start, Octile(_grid, start, _goal));

            while (!openSet.IsEmpty)
            {
                int u = openSet.Pop();
                if (done[u])
                {
                    continue; // a stale entry: u was expanded earlier at a lower cost
                }
                done[u] = true;
                Expanded += 1;
                _t.Set("expanded", Expanded);
                _grid.MarkCell(u, "active");
                if (u == _goal)
                {
                    break;
                }
                foreach ((int dr, int dc) in Directions(u, parent[u]))
                {
                    _t.Set("scan", CompassName(dr, dc));
                    int v = Jump(_grid.Row(u), _grid.Col(u), dr, dc);
                    if (v == -1 || done[v])
                    {
                        continue;
                    }
                    Explain(v, dr, dc);
                    int candidate = cost[u] + Octile(_grid, u, v);
                    if (cost[v] == -1 || candidate < cost[v])
                    {
                        cost[v] = candidate;
                        parent[v] = u;
                        _shown[v] = true;
                        _grid.SetCell(v, candidate);
                        _grid.MarkCell(v, "frontier");
                        openSet.Push(v, candidate + Octile(_grid, v, _goal));
                    }
                }
                _grid.MarkCell(u, "done");
            }

            if (!done[_goal])
            {
                _t.Note("The open set is empty: there is no route to the goal");
                return [];
            }
            _t.Set("path cost", cost[_goal]);
            return MarkPath(parent);
        }

        /// <summary>
        /// Scan from (r, c) in direction (dr, dc) and return the first jump point, or -1 if the scan ends at a wall.
        /// A jump point is the goal, a cell with a forced neighbour, or a cell on a diagonal from which a straight
        /// scan finds one of those.
        /// </summary>
        private int Jump(int r, int c, int dr, int dc)
        {
            while (CanStep(_grid, r, c, dr, dc))
            {
                r += dr;
                c += dc;
                int cell = _grid.Cell(r, c);
                if (cell == _goal)
                {
                    return cell;
                }
                if (dr == 0 || dc == 0)
                {
                    if (Forced(_grid, r, c, dr, dc, 1) || Forced(_grid, r, c, dr, dc, -1))
                    {
                        return cell;
                    }
                }
                else if (Jump(r, c, dr, 0) != -1)
                {
                    return cell;
                }
                else if (Jump(r, c, 0, dc) != -1)
                {
                    return cell;
                }
                PassOver(cell);
            }
            return -1;
        }

        /// <summary>Show that a scan went through a cell without stopping: it never enters the queue from this direction.</summary>
        private void PassOver(int cell)
        {
            if (!_shown[cell])
            {
                _shown[cell] = true;
                Scanned += 1;
                _grid.MarkCell(cell, "visited");
            }
        }

        /// <summary>
        /// The directions worth scanning from a cell, given the jump point it was reached from. Every other
        /// direction leads to cells that are reached at least as cheaply without passing through this cell.
        /// </summary>
        private List<(int Dr, int Dc)> Directions(int cell, int parent)
        {
            if (parent == -1)
            {
                return [.. Compass];
            }
            int r = _grid.Row(cell), c = _grid.Col(cell);
            int dr = Math.Sign(r - _grid.Row(parent));
            int dc = Math.Sign(c - _grid.Col(parent));
            if (dr != 0 && dc != 0)
            {
                return [(dr, 0), (0, dc), (dr, dc)];
            }
            List<(int Dr, int Dc)> result = [(dr, dc)];
            foreach (int side in new[] { 1, -1 })
            {
                if (Forced(_grid, r, c, dr, dc, side))
                {
                    result.Add((side * dc, side * dr));
                    result.Add((dr + side * dc, dc + side * dr));
                }
            }
            return result;
        }

        /// <summary>Say why a scan stopped at v, the first time a straight scan stops and the first time a diagonal one does.</summary>
        private void Explain(int v, int dr, int dc)
        {
            int kind = dr == 0 || dc == 0 ? 0 : 1;
            if (v == _goal || _explained[kind])
            {
                return;
            }
            _explained[kind] = true;
            string where = $"({_grid.Row(v)}, {_grid.Col(v)})";
            if (kind == 0)
            {
                _t.Note($"The scan stops at {where}: a wall hides the cell beside it from the cells behind, "
                    + "so a best path to that cell may have to turn here");
            }
            else
            {
                _t.Note($"The diagonal scan stops at {where}: a straight scan from it reaches the goal or a cell "
                    + "where a path may turn, so a best path may leave the diagonal here");
            }
        }

        /// <summary>Walk back from the goal through the jump points, filling in the cells between them.</summary>
        private List<int> MarkPath(int[] parent)
        {
            var path = new List<int> { _goal };
            int cell = _goal;
            while (parent[cell] != -1)
            {
                int previous = parent[cell];
                int r = _grid.Row(cell), c = _grid.Col(cell);
                int dr = Math.Sign(_grid.Row(previous) - r);
                int dc = Math.Sign(_grid.Col(previous) - c);
                while (cell != previous)
                {
                    r += dr;
                    c += dc;
                    cell = _grid.Cell(r, c);
                    path.Add(cell);
                }
            }
            path.Reverse();
            foreach (int step in path)
            {
                _grid.MarkCell(step, "path");
            }
            return path;
        }
    }

    /// <summary>
    /// How many cells plain A* takes off its queue on the same map, with the same costs and the same estimate.
    /// It uses one of the tracer's queues so that ties are broken the same way in every language.
    /// </summary>
    private static int AStarExpansions(TracedGrid grid, Tracer t, int start, int goal)
    {
        int[] cost = Enumerable.Repeat(-1, grid.Size).ToArray();
        bool[] done = new bool[grid.Size];
        TracedPriorityQueue queue = t.PriorityQueue("a-star");
        cost[start] = 0;
        queue.Push(start, Octile(grid, start, goal));
        int expanded = 0;
        while (!queue.IsEmpty)
        {
            int u = queue.Pop();
            if (done[u])
            {
                continue;
            }
            done[u] = true;
            expanded += 1;
            if (u == goal)
            {
                break;
            }
            int r = grid.Row(u), c = grid.Col(u);
            foreach ((int dr, int dc) in Compass)
            {
                if (CanStep(grid, r, c, dr, dc))
                {
                    int v = grid.Cell(r + dr, c + dc);
                    int candidate = cost[u] + (dr == 0 || dc == 0 ? Straight : Diagonal);
                    if (cost[v] == -1 || candidate < cost[v])
                    {
                        cost[v] = candidate;
                        queue.Push(v, candidate + Octile(grid, v, goal));
                    }
                }
            }
        }
        return expanded;
    }

    /// <summary>
    /// Return the cells of a cheapest path from start to goal, or an empty list if there is none.
    /// Steps go to any of the eight neighbours; a diagonal step may not cut a corner.
    /// </summary>
    public static List<int> FindPath(TracedGrid grid, Tracer t, int start, int goal)
    {
        var search = new Search(grid, t, goal);
        List<int> path = search.Run(start);
        t.Pause(); // the comparison is not part of the search: run it without recording
        int plain = AStarExpansions(grid, t, start, goal);
        t.Resume();
        t.Note($"Jump point search took {search.Expanded} cells off its queue and scanned {search.Scanned}. "
            + $"A* on the same map takes {plain} cells off its queue");
        return path;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid grid = t.Grid("grid", input.GetProperty("grid"));
        JsonElement start = input.GetProperty("start"), goal = input.GetProperty("goal");
        FindPath(grid, t, grid.Cell(start[0].GetInt32(), start[1].GetInt32()), grid.Cell(goal[0].GetInt32(), goal[1].GetInt32()));
    }
}
