// D* Lite: plan backwards from the goal, then, when a wall appears, repair only the costs that it changed.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class DStarLite
{
    public const int Infinity = 1_000_000; // the cost of a cell with no route to the goal; shown as an empty cell
    private const int Scale = 100; // a key [k1, k2] goes into the queue as the one number k1 * Scale + k2 (every k2 here is below 100)

    /// <summary>a + b, where anything plus infinity is infinity.</summary>
    private static int Plus(int a, int b) => a >= Infinity || b >= Infinity ? Infinity : a + b;

    /// <summary>
    /// The planner. g is a cell's cost to the goal as last worked out; rhs is what its neighbours say it should be.
    /// A cell whose two numbers differ is inconsistent and waits in the queue. Search runs from the goal towards the
    /// robot, so a cost is the length of the best route from the cell to the goal.
    /// </summary>
    public sealed class Planner
    {
        private readonly TracedGrid _grid; // shows g; the search and the robot are drawn here
        private readonly TracedGrid _rhsGrid; // shows rhs
        private readonly Tracer _t;
        public int Start; // where the robot is
        private readonly int _goal;
        public readonly bool[] Blocked; // walls that appeared after the map was drawn
        private readonly int[] _g;
        public readonly int[] Rhs;
        private readonly bool[] _queued;
        private readonly int[] _queuedKey;
        private readonly TracedPriorityQueue _open;
        public int Km; // how far the robot has moved since the first search: keeps old keys comparable
        public int Expanded;
        public string ExpandedState = "visited"; // the colour of a cell expanded by this search
        private readonly string[] _shown; // each cell's search colour, under the robot's plan
        public readonly bool[] Walked;

        public Planner(TracedGrid grid, TracedGrid rhsGrid, Tracer t, int start, int goal, bool[] blocked)
        {
            _grid = grid;
            _rhsGrid = rhsGrid;
            _t = t;
            Start = start;
            _goal = goal;
            Blocked = blocked;
            _g = Enumerable.Repeat(Infinity, grid.Size).ToArray();
            Rhs = Enumerable.Repeat(Infinity, grid.Size).ToArray();
            _queued = new bool[grid.Size];
            _queuedKey = new int[grid.Size];
            _open = t.PriorityQueue("open", of: "g");
            _shown = Enumerable.Repeat("idle", grid.Size).ToArray();
            Walked = new bool[grid.Size];
            SetRhs(goal, 0);
            UpdateVertex(goal);
        }

        // -- costs ---------------------------------------------------------------------------

        /// <summary>The Manhattan distance: never more than the true number of steps.</summary>
        public int H(int a, int b) => Math.Abs(_grid.Row(a) - _grid.Row(b)) + Math.Abs(_grid.Col(a) - _grid.Col(b));

        /// <summary>The cost of a step between neighbouring cells: 1, or infinity into or out of a new wall.</summary>
        private int Cost(int a, int b) => Blocked[a] || Blocked[b] ? Infinity : 1;

        /// <summary>The queue key [min(g, rhs) + h(robot, s) + km, min(g, rhs)], packed into one number.</summary>
        private int Key(int s)
        {
            int m = Math.Min(_g[s], Rhs[s]);
            return (m + H(Start, s) + Km) * Scale + m;
        }

        /// <summary>rhs as its definition says: the cheapest step to a neighbour plus that neighbour's g.</summary>
        private int BestRhs(int s)
        {
            int n = NextStep(s);
            return n == -1 ? Infinity : Plus(Cost(s, n), _g[n]);
        }

        // -- what is shown -------------------------------------------------------------------

        private void SetG(int s, int value)
        {
            _g[s] = value;
            if (value == Infinity)
            {
                _grid.Clear(_grid.Row(s), _grid.Col(s));
            }
            else
            {
                _grid.SetCell(s, value);
            }
        }

        private void SetRhs(int s, int value)
        {
            Rhs[s] = value;
            if (value == Infinity)
            {
                _rhsGrid.Clear(_rhsGrid.Row(s), _rhsGrid.Col(s));
            }
            else
            {
                _rhsGrid.SetCell(s, value);
            }
        }

        /// <summary>Colour a cell by what the search did to it, unless the robot, the goal or a new wall is there.</summary>
        private void Paint(int s, string state)
        {
            _shown[s] = state;
            if (s != Start && s != _goal && !Walked[s] && !Blocked[s])
            {
                _grid.MarkCell(s, state);
            }
        }

        // -- the algorithm -------------------------------------------------------------------

        /// <summary>Put u in the queue if it is inconsistent, with its current key; forget it if it is not.</summary>
        private void UpdateVertex(int u)
        {
            if (_g[u] != Rhs[u])
            {
                int k = Key(u);
                if (!_queued[u] || _queuedKey[u] != k)
                {
                    _queued[u] = true;
                    _queuedKey[u] = k;
                    _open.Push(u, k);
                    Paint(u, "frontier");
                }
            }
            else if (_queued[u])
            {
                _queued[u] = false; // its entry stays in the queue, out of date, and is dropped when it comes up
            }
        }

        /// <summary>Expand inconsistent cells in key order until the robot's cell is consistent and no key is smaller.</summary>
        public void ComputeShortestPath()
        {
            Expanded = 0;
            while (!_open.IsEmpty && (_open.MinPriority < Key(Start) || Rhs[Start] > _g[Start]))
            {
                double kOld = _open.MinPriority;
                int u = _open.Pop();
                if (!_queued[u] || _queuedKey[u] != kOld)
                {
                    continue; // an out-of-date entry
                }
                int kNew = Key(u);
                if (kOld < kNew)
                {
                    _queuedKey[u] = kNew; // the robot has moved since u was queued: queue it again, later
                    _open.Push(u, kNew);
                }
                else if (_g[u] > Rhs[u])
                {
                    // Overconsistent: a cheaper route was found. Settle it and tell the neighbours.
                    _queued[u] = false;
                    SetG(u, Rhs[u]);
                    Expanded++;
                    Paint(u, ExpandedState);
                    foreach (int s in _grid.Neighbors(u))
                    {
                        int candidate = Plus(Cost(s, u), _g[u]);
                        if (s != _goal && candidate < Rhs[s])
                        {
                            SetRhs(s, candidate);
                        }
                        UpdateVertex(s);
                    }
                }
                else
                {
                    // Underconsistent: the route u relied on got dearer. Forget g, and recheck whoever relied on u.
                    int gOld = _g[u];
                    SetG(u, Infinity);
                    Expanded++;
                    Paint(u, ExpandedState);
                    foreach (int s in _grid.Neighbors(u))
                    {
                        if (s != _goal && Rhs[s] == Plus(Cost(s, u), gOld))
                        {
                            SetRhs(s, BestRhs(s));
                        }
                        UpdateVertex(s);
                    }
                    UpdateVertex(u);
                }
            }
            _t.Set("expanded", Expanded);
        }

        /// <summary>A wall appears at b: every step into or out of b now costs infinity. Fix the rhs of the cells this touches.</summary>
        public void AddWall(int b)
        {
            int gB = _g[b];
            Blocked[b] = true;
            _grid.MarkCell(b, "rejected");
            _rhsGrid.MarkCell(b, "rejected");
            foreach (int s in _grid.Neighbors(b))
            {
                int before = Blocked[s] ? Infinity : 1; // what the step from s into b cost until now
                if (s != _goal && Rhs[s] == Plus(before, gB))
                {
                    SetRhs(s, BestRhs(s)); // s's best step was into b
                }
                UpdateVertex(s);
            }
            if (Rhs[b] != Infinity)
            {
                SetRhs(b, Infinity); // no step out of b is possible any more
            }
            UpdateVertex(b);
        }

        /// <summary>The neighbour with the cheapest step plus cost to the goal, or -1 if every one is infinite. Untraced.</summary>
        public int NextStep(int s)
        {
            int r = _grid.Row(s), c = _grid.Col(s);
            int best = -1, bestCost = Infinity;
            foreach ((int nr, int nc) in new[] { (r - 1, c), (r, c + 1), (r + 1, c), (r, c - 1) })
            {
                if (nr >= 0 && nr < _grid.Rows && nc >= 0 && nc < _grid.Cols && !_grid.IsWall(nr, nc))
                {
                    int n = _grid.Cell(nr, nc);
                    int through = Plus(Cost(s, n), _g[n]);
                    if (through < bestCost)
                    {
                        best = n;
                        bestCost = through;
                    }
                }
            }
            return best;
        }

        /// <summary>The cells from the robot to the goal, always taking the next step.</summary>
        public List<int> Plan()
        {
            var cells = new List<int> { Start };
            while (cells[^1] != _goal)
            {
                cells.Add(NextStep(cells[^1]));
            }
            return cells;
        }

        /// <summary>Draw the robot's plan, or with state null put back the search colours under it.</summary>
        public void ShowPlan(List<int> cells, string? state)
        {
            foreach (int s in cells)
            {
                if (s != Start && s != _goal && !Walked[s])
                {
                    _grid.MarkCell(s, state ?? _shown[s]);
                }
            }
        }
    }

    /// <summary>How many cells a new search on the changed map would expand. Run without recording.</summary>
    private static int FromScratch(TracedGrid grid, TracedGrid rhsGrid, Tracer t, int start, int goal, bool[] blocked)
    {
        t.Pause();
        var planner = new Planner(grid, rhsGrid, t, start, goal, (bool[])blocked.Clone());
        planner.ComputeShortestPath();
        t.Resume();
        return planner.Expanded;
    }

    /// <summary>
    /// Move a robot from start to goal, replanning when new walls appear. Returns the cells it walked through.
    /// `changes` lists, for a number of moves, the cells that become walls once the robot has made that many.
    /// </summary>
    public static List<int> Navigate(TracedGrid grid, TracedGrid rhsGrid, Tracer t, int start, int goal, List<(int After, List<int> Cells)> changes)
    {
        var planner = new Planner(grid, rhsGrid, t, start, goal, new bool[grid.Size]);
        grid.MarkCell(goal, "target");
        rhsGrid.MarkCell(goal, "target");
        grid.MarkCell(start, "pivot");
        planner.ComputeShortestPath();
        List<int> planned = planner.Rhs[start] != Infinity ? planner.Plan() : [];
        planner.ShowPlan(planned, "path");
        var walked = new List<int> { start };
        int last = start;
        int moves = 0;
        while (planner.Start != goal)
        {
            if (planner.Rhs[planner.Start] == Infinity)
            {
                t.Note("rhs of the robot's cell is infinite: no route to the goal is left");
                break;
            }
            int step = planner.NextStep(planner.Start);
            planner.Walked[planner.Start] = true;
            grid.MarkCell(planner.Start, "done");
            planner.Start = step;
            grid.MarkCell(step, "pivot");
            walked.Add(step);
            moves++;
            t.Set("moves", moves);
            var newWalls = changes.Where(change => change.After == moves).SelectMany(change => change.Cells).ToList();
            if (newWalls.Count == 0 || step == goal)
            {
                continue;
            }
            t.Note("The robot sees new walls: every step into one now costs infinity. Repair the plan instead of starting again");
            planner.ShowPlan(planned, null);
            planner.Km += planner.H(last, planner.Start);
            last = planner.Start;
            t.Set("km", planner.Km);
            foreach (int b in newWalls)
            {
                if (b != planner.Start && b != goal && !planner.Blocked[b] && !grid.IsWall(grid.Row(b), grid.Col(b)))
                {
                    planner.AddWall(b);
                }
            }
            planner.ExpandedState = "tree";
            planner.ComputeShortestPath();
            int fresh = FromScratch(grid, rhsGrid, t, planner.Start, goal, planner.Blocked);
            t.Note($"Cells expanded to repair the plan: {planner.Expanded}. A new search from scratch would expand {fresh}");
            planned = planner.Rhs[planner.Start] != Infinity ? planner.Plan() : [];
            planner.ShowPlan(planned, "path");
        }
        return walked;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Robot");
        t.Legend("done", "Walked");
        t.Legend("rejected", "New wall");
        t.Legend("visited", "Expanded");
        t.Legend("tree", "Repaired");
        TracedGrid grid = t.Grid("g", input.GetProperty("grid"));
        TracedGrid rhsGrid = t.Grid("rhs", input.GetProperty("grid"));
        var changes = new List<(int After, List<int> Cells)>();
        foreach (JsonElement change in input.GetProperty("changes").EnumerateArray())
        {
            var cells = change.GetProperty("walls").EnumerateArray().Select(w => grid.Cell(w[0].GetInt32(), w[1].GetInt32())).ToList();
            changes.Add((change.GetProperty("after").GetInt32(), cells));
        }
        JsonElement start = input.GetProperty("start"), goal = input.GetProperty("goal");
        Navigate(grid, rhsGrid, t, grid.Cell(start[0].GetInt32(), start[1].GetInt32()), grid.Cell(goal[0].GetInt32(), goal[1].GetInt32()), changes);
    }
}
