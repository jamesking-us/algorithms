// Q-learning: learn how good every move is in every cell of a grid world, only by trying moves.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>
/// An agent in a grid world, and its estimate of every move in every cell.
/// Reaching the goal is worth +1 and falling into the pit -1, and either ends an episode. Every
/// move earns the step reward and always succeeds, except that a move into a wall or off the
/// grid leaves the agent where it is.
/// </summary>
public sealed class QLearning
{
    // The four moves, in the order of the table's columns.
    private static readonly string[] Arrows = ["↑", "→", "↓", "←"];
    private static readonly int[] RowStep = [-1, 0, 1, 0];
    private static readonly int[] ColStep = [0, 1, 0, -1];

    private readonly TracedGrid _world;
    private readonly int _start;
    private readonly int _goal;
    private readonly int _pit;
    private readonly double _stepReward;
    private readonly double _discount;
    private readonly double _learningRate;
    private readonly double _epsilon;
    private readonly Prng _prng;
    private readonly Tracer _t;
    private readonly double[][] _q;
    private readonly bool[][] _tried;
    private readonly int[] _rowOf;
    private readonly TracedGrid _table;

    public QLearning(TracedGrid world, int start, int goal, int pit, double stepReward, double discount,
        double learningRate, double epsilon, Prng prng, Tracer t)
    {
        _world = world;
        _start = start;
        _goal = goal;
        _pit = pit;
        _stepReward = stepReward;
        _discount = discount;
        _learningRate = learningRate;
        _epsilon = epsilon;
        _prng = prng;
        _t = t;
        _q = new double[world.Size][];
        _tried = new bool[world.Size][];
        // The table has a row for every cell in which the agent has a choice to make.
        _rowOf = new int[world.Size];
        var labels = new List<string>();
        for (int cell = 0; cell < world.Size; cell++)
        {
            _q[cell] = new double[4];
            _tried[cell] = new bool[4];
            _rowOf[cell] = -1;
            if (cell != goal && cell != pit && !world.IsWall(world.Row(cell), world.Col(cell)))
            {
                _rowOf[cell] = labels.Count;
                labels.Add($"{world.Row(cell)},{world.Col(cell)}");
            }
        }
        _table = t.Table("q", labels, Arrows);
        world.SetCell(goal, 100);
        world.MarkCell(goal, "target");
        world.SetCell(pit, -100);
        world.MarkCell(pit, "rejected");
    }

    /// <summary>A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers.</summary>
    private static int Hundredths(double value)
    {
        if (value < 0)
        {
            return -(int)(-value * 100.0 + 0.5);
        }
        return (int)(value * 100.0 + 0.5);
    }

    /// <summary>The move with the highest estimate, the first of them if several are equal.</summary>
    private static int BestOf(double[] estimates)
    {
        int best = 0;
        for (int move = 1; move < 4; move++)
        {
            if (estimates[move] > estimates[best])
            {
                best = move;
            }
        }
        return best;
    }

    /// <summary>The cell a move leads to: the same cell when a wall or the edge is in the way.</summary>
    private int After(int cell, int move)
    {
        int r = _world.Row(cell) + RowStep[move];
        int c = _world.Col(cell) + ColStep[move];
        if (r < 0 || r >= _world.Rows || c < 0 || c >= _world.Cols || _world.IsWall(r, c))
        {
            return cell;
        }
        return _world.Cell(r, c);
    }

    /// <summary>What being in a cell is worth: the exits are given, elsewhere it is the estimate of the best move.</summary>
    private double Worth(int cell)
    {
        if (cell == _goal)
        {
            return 1.0;
        }
        if (cell == _pit)
        {
            return -1.0;
        }
        return _q[cell][BestOf(_q[cell])];
    }

    /// <summary>Mostly the best move known so far, but now and then a random one, so that every move gets tried.</summary>
    private int Choose(int cell)
    {
        if (_prng.NextDouble() < _epsilon)
        {
            _t.Note("A random move this time, to explore");
            return _prng.NextInt(4);
        }
        return BestOf(_q[cell]);
    }

    /// <summary>Walk from the start until an exit or the step limit, learning from every move. Returns the steps taken.</summary>
    private int RunEpisode(int maxSteps)
    {
        int cell = _start;
        _world.MarkCell(cell, "active");
        int steps = 0;
        while (cell != _goal && cell != _pit && steps < maxSteps)
        {
            int move = Choose(cell);
            _table.Mark(_rowOf[cell], move, "active");
            int arrived = After(cell, move);
            if (arrived != cell)
            {
                _world.MarkCell(cell, "idle");
                if (arrived != _goal && arrived != _pit)
                {
                    _world.MarkCell(arrived, "active");
                }
            }
            steps++;

            // What the move turned out to be worth: its reward, and the discounted worth of where it led.
            double target = _stepReward + _discount * Worth(arrived);
            _t.Set("target", Hundredths(target));
            int before = Hundredths(Worth(cell));
            // Move the estimate part of the way from what it was towards the target.
            _q[cell][move] += _learningRate * (target - _q[cell][move]);
            _tried[cell][move] = true;
            _table.Set(_rowOf[cell], move, Hundredths(_q[cell][move]));
            if (Hundredths(Worth(cell)) != before)
            {
                _world.SetCell(cell, Hundredths(Worth(cell)));
            }
            _table.Mark(_rowOf[cell], move, "idle");
            cell = arrived;
        }
        if (cell != _goal && cell != _pit)
        {
            _world.MarkCell(cell, "idle");
        }
        _t.Set("target", null);
        return steps;
    }

    /// <summary>Bring both tables up to date, given the estimates they showed last.</summary>
    private void ShowChanges(double[][] shown, bool[][] shownTried)
    {
        for (int cell = 0; cell < _world.Size; cell++)
        {
            if (_rowOf[cell] == -1)
            {
                continue;
            }
            for (int move = 0; move < 4; move++)
            {
                bool changed = Hundredths(_q[cell][move]) != Hundredths(shown[cell][move]);
                if (_tried[cell][move] && (changed || !shownTried[cell][move]))
                {
                    _table.Set(_rowOf[cell], move, Hundredths(_q[cell][move]));
                }
            }
            if (Hundredths(Worth(cell)) != Hundredths(shown[cell][BestOf(shown[cell])]))
            {
                _world.SetCell(cell, Hundredths(Worth(cell)));
            }
        }
    }

    /// <summary>
    /// Run the episodes. The first is shown move by move, the rest only by what they changed.
    /// The tables are brought up to date after episodes 2, 4, 8 and so on, and after the last one.
    /// The chart shows the average length of the episodes since the previous point.
    /// </summary>
    public void Learn(int episodes, int maxSteps)
    {
        TracedPlot chart = _t.Plot("length", ["steps"], "episode", "steps per episode");
        double[][] shown = _q.Select(row => (double[])row.Clone()).ToArray();
        bool[][] shownTried = _tried.Select(row => (bool[])row.Clone()).ToArray();
        int nextReport = 1;
        int steps = 0;
        int since = 0;
        _t.Set("episode", 1);
        for (int episode = 1; episode <= episodes; episode++)
        {
            steps += RunEpisode(maxSteps);
            since++;
            if (episode != nextReport && episode != episodes)
            {
                continue;
            }
            if (episode > 1)
            {
                _t.Resume();
                _t.Set("episode", episode);
                ShowChanges(shown, shownTried);
            }
            chart.Add("steps", episode, (double)steps / since);
            if (episode == episodes)
            {
                break;
            }
            if (episode == 1)
            {
                _t.Note("Later episodes repeat exactly these steps. From here on the tables are "
                    + "brought up to date after episodes 2, 4, 8 and so on");
            }
            shown = _q.Select(row => (double[])row.Clone()).ToArray();
            shownTried = _tried.Select(row => (bool[])row.Clone()).ToArray();
            nextReport = 2 * nextReport;
            steps = 0;
            since = 0;
            _t.Pause(); // the episodes up to the next report run, but their steps are not recorded
        }
    }

    /// <summary>Follow the best known move from the start until an exit. Returns the cells passed through.</summary>
    public List<int> GreedyPath()
    {
        List<int> path = [_start];
        bool[] onPath = new bool[_world.Size];
        int cell = _start;
        while (cell != _goal && cell != _pit)
        {
            onPath[cell] = true;
            _world.MarkCell(cell, "path");
            int move = BestOf(_q[cell]);
            _table.Mark(_rowOf[cell], move, "path");
            cell = After(cell, move);
            if (onPath[cell])
            {
                _t.Note("The best known moves from the start never reach an exit: not enough has been learned yet");
                return path;
            }
            path.Add(cell);
        }
        if (cell == _goal)
        {
            _t.Note($"The best known moves from the start reach the goal in {path.Count - 1} steps");
        }
        else
        {
            _t.Note($"The best known moves from the start end in the pit after {path.Count - 1} steps");
        }
        return path;
    }

    private static int CellAt(TracedGrid world, JsonElement position) =>
        world.Cell(position[0].GetInt32(), position[1].GetInt32());

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid world = t.Grid("world", input.GetProperty("world"));
        var agent = new QLearning(world, CellAt(world, input.GetProperty("start")),
            CellAt(world, input.GetProperty("goal")), CellAt(world, input.GetProperty("pit")),
            input.GetProperty("step_reward").GetDouble(), input.GetProperty("discount").GetDouble(),
            input.GetProperty("learning_rate").GetDouble(), input.GetProperty("epsilon").GetDouble(),
            new Prng(input.GetProperty("seed").GetUInt64()), t);
        agent.Learn(input.GetProperty("episodes").GetInt32(), input.GetProperty("max_steps").GetInt32());
        agent.GreedyPath();
    }
}
