// Policy iteration: work out what a fixed plan is worth, improve the plan with that, and repeat until it holds.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>
/// Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Every
/// other move earns the step reward and always succeeds. The policy is an arrow out of every cell.
/// </summary>
public sealed class PolicyIteration
{
    private const string Arrows = "↑→↓←"; // the four moves, in the order a cell's neighbours are listed
    private static readonly int[] RowStep = [-1, 0, 1, 0];
    private static readonly int[] ColStep = [0, 1, 0, -1];

    /// <summary>The open cells of a map as the states of a graph, with an arrow to each open cell next door.</summary>
    public sealed class GridWorld
    {
        private readonly int _rows;
        private readonly int _cols;
        private readonly List<int> _row = [];
        private readonly List<int> _col = [];

        /// <summary>The state of each open cell, or -1 for a wall.</summary>
        public int[,] State { get; }

        public GridWorld(IReadOnlyList<string> cells)
        {
            _rows = cells.Count;
            _cols = cells[0].Length;
            State = new int[_rows, _cols];
            for (int r = 0; r < _rows; r++)
            {
                for (int c = 0; c < _cols; c++)
                {
                    State[r, c] = -1;
                    if (cells[r][c] != '#')
                    {
                        State[r, c] = _row.Count;
                        _row.Add(r);
                        _col.Add(c);
                    }
                }
            }
        }

        /// <summary>The state one move away, or -1 if a wall or the edge is in the way.</summary>
        public int NextTo(int s, int move)
        {
            int r = _row[s] + RowStep[move];
            int c = _col[s] + ColStep[move];
            if (r < 0 || r >= _rows || c < 0 || c >= _cols)
            {
                return -1;
            }
            return State[r, c];
        }

        /// <summary>States where the cells are; the exits have no way out.</summary>
        public JsonElement Drawing(int goal, int pit)
        {
            var nodes = new List<object>();
            var edges = new List<int[]>();
            for (int s = 0; s < _row.Count; s++)
            {
                double x = (_col[s] + 0.5) / _cols;
                double y = (_row[s] + 0.5) / _rows;
                nodes.Add(new { label = $"{_row[s]},{_col[s]}", x, y });
                if (s != goal && s != pit)
                {
                    for (int move = 0; move < 4; move++)
                    {
                        if (NextTo(s, move) != -1)
                        {
                            edges.Add([s, NextTo(s, move)]);
                        }
                    }
                }
            }
            return JsonSerializer.SerializeToElement(new { directed = true, nodes, edges });
        }
    }

    private readonly GridWorld _world;
    private readonly TracedGraph _graph;
    private readonly int _goal;
    private readonly int _pit;
    private readonly double _stepReward;
    private readonly double _discount;
    private readonly Tracer _t;

    /// <summary>What each state is worth under the current policy, as far as it has been worked out.</summary>
    public double[] Values { get; }

    /// <summary>The state each state's arrow leads to; -1 at the exits.</summary>
    public int[] Policy { get; }

    public PolicyIteration(GridWorld world, TracedGraph graph, int goal, int pit, double stepReward, double discount, Tracer t)
    {
        _world = world;
        _graph = graph;
        _goal = goal;
        _pit = pit;
        _stepReward = stepReward;
        _discount = discount;
        _t = t;
        Values = new double[graph.Size];
        Values[goal] = 1.0;
        Values[pit] = -1.0;
        Policy = Enumerable.Repeat(-1, graph.Size).ToArray();
    }

    /// <summary>Whether the player has a move to choose in this state.</summary>
    private bool Chooses(int s) => s != _goal && s != _pit && Policy[s] != -1;

    /// <summary>Every cell starts with the same move where it can make it, or the next one clockwise that it can.</summary>
    private void FirstPolicy(int firstMove)
    {
        for (int s = 0; s < _graph.Size; s++)
        {
            if (s == _goal || s == _pit)
            {
                continue;
            }
            for (int turn = 0; turn < 4; turn++)
            {
                int target = _world.NextTo(s, (firstMove + turn) % 4);
                if (target != -1)
                {
                    Policy[s] = target;
                    _graph.MarkEdge(s, target, "tree");
                    break;
                }
            }
        }
    }

    /// <summary>One pass of the update V(s) = step reward + discount × V(where the arrow leads), in place.</summary>
    private double Sweep()
    {
        double largest = 0.0;
        for (int s = 0; s < _graph.Size; s++)
        {
            if (!Chooses(s))
            {
                continue;
            }
            _graph.MarkNode(s, "active");
            double value = _stepReward + _discount * Values[Policy[s]];
            double change = value - Values[s];
            if (change < 0)
            {
                change = -change;
            }
            largest = Math.Max(largest, change);
            Values[s] = value;
            _graph.SetValue(s, value);
            _graph.MarkNode(s, "idle");
        }
        return largest;
    }

    /// <summary>
    /// Find what the current policy is worth from every cell by sweeping until the values settle.
    /// With `shown` the first sweep is recorded state by state; the rest only by their result.
    /// </summary>
    private int Evaluate(double tolerance, int maxSweeps, bool shown)
    {
        double[] before = (double[])Values.Clone();
        if (!shown)
        {
            _t.Pause();
        }
        int sweeps = 0;
        while (true)
        {
            double change = Sweep();
            sweeps++;
            if (sweeps == 1 && shown)
            {
                _t.Note("Later sweeps repeat these steps until no value moves by more than the tolerance");
                _t.Pause();
            }
            if (change < tolerance || sweeps == maxSweeps)
            {
                break;
            }
        }
        _t.Resume();
        for (int s = 0; s < _graph.Size; s++)
        {
            if (Values[s] != before[s])
            {
                _graph.SetValue(s, Values[s]); // what the unrecorded sweeps changed
            }
        }
        return sweeps;
    }

    /// <summary>Point every arrow at the neighbour that is worth most, if it is better than where it points now.</summary>
    private int Improve()
    {
        int changed = 0;
        for (int s = 0; s < _graph.Size; s++)
        {
            if (!Chooses(s))
            {
                continue;
            }
            _graph.MarkNode(s, "active");
            int best = Policy[s];
            double bestWorth = _stepReward + _discount * Values[best];
            foreach (int target in _graph.Neighbors(s))
            {
                double worth = _stepReward + _discount * Values[target];
                if (worth > bestWorth) // only a strictly better move replaces the current one
                {
                    best = target;
                    bestWorth = worth;
                }
            }
            if (best != Policy[s])
            {
                _graph.MarkEdge(s, Policy[s], "idle");
                _graph.MarkEdge(s, best, "tree");
                Policy[s] = best;
                changed++;
            }
            _graph.MarkNode(s, "idle");
        }
        return changed;
    }

    /// <summary>Alternate evaluation and improvement until no arrow changes. Returns the number of rounds.</summary>
    public int Solve(int firstMove, double tolerance, int maxSweeps)
    {
        FirstPolicy(firstMove);
        int rounds = 0;
        while (true)
        {
            rounds++;
            _t.Set("round", rounds);
            int sweeps = Evaluate(tolerance, maxSweeps, rounds == 1);
            if (sweeps == maxSweeps)
            {
                _t.Note($"The values of this policy stopped at the limit of {maxSweeps} sweeps, still changing");
            }
            else
            {
                _t.Note($"The values of this policy settled after {sweeps} sweeps. Now improve it");
            }
            int changed = Improve();
            if (changed == 0)
            {
                _t.Note($"No arrow changed: the policy is optimal after {rounds} rounds");
                return rounds;
            }
            if (changed == 1)
            {
                _t.Note("1 arrow changed; work out what the new policy is worth");
            }
            else
            {
                _t.Note($"{changed} arrows changed; work out what the new policy is worth");
            }
        }
    }

    /// <summary>Follow the arrows from the start until the game ends or a state comes round again.</summary>
    public List<int> Follow(int start)
    {
        var path = new List<int> { start };
        var seen = new bool[_graph.Size];
        int s = start;
        _graph.MarkNode(s, "path");
        while (Chooses(s) && !seen[s])
        {
            seen[s] = true;
            _graph.MarkEdge(s, Policy[s], "path");
            s = Policy[s];
            _graph.MarkNode(s, "path");
            path.Add(s);
        }
        if (s == _goal)
        {
            _t.Note($"From the start the policy reaches the goal in {path.Count - 1} steps");
        }
        else if (s == _pit)
        {
            _t.Note($"From the start the policy walks into the pit after {path.Count - 1} steps: every other way costs more");
        }
        else
        {
            _t.Note("From the start the policy goes round in a circle: nothing makes an exit worth reaching");
        }
        return path;
    }

    private static int StateAt(GridWorld world, JsonElement position) =>
        world.State[position[0].GetInt32(), position[1].GetInt32()];

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("tree", "Policy");
        var cells = input.GetProperty("world").GetProperty("cells").EnumerateArray().Select(row => row.GetString()!).ToList();
        var world = new GridWorld(cells);
        int start = StateAt(world, input.GetProperty("start"));
        int goal = StateAt(world, input.GetProperty("goal"));
        int pit = StateAt(world, input.GetProperty("pit"));
        TracedGraph graph = t.Graph("world", world.Drawing(goal, pit));
        graph.SetValue(goal, 1.0);
        graph.MarkNode(goal, "target");
        graph.SetValue(pit, -1.0);
        graph.MarkNode(pit, "rejected");
        var solver = new PolicyIteration(world, graph, goal, pit, input.GetProperty("step_reward").GetDouble(),
            input.GetProperty("discount").GetDouble(), t);
        solver.Solve(Arrows.IndexOf(input.GetProperty("first_move").GetString()!, StringComparison.Ordinal),
            input.GetProperty("tolerance").GetDouble(), input.GetProperty("max_sweeps").GetInt32());
        solver.Follow(start);
    }
}
