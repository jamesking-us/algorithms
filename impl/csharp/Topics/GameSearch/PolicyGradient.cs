// Policy gradient (REINFORCE): keep a preference for every move in every cell, turn the preferences into
// probabilities with a softmax, walk whole episodes by sampling from them, and after each episode push the
// preference of every move made up or down in proportion to the return that followed it.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>
/// An agent in a grid world whose only knowledge is a table of preferences, one per move per cell.
/// Every move earns the step reward (a cost, when it is negative), reaching the goal earns the goal
/// reward as well and ends the episode. A move into a wall or off the grid leaves the agent where it is.
/// </summary>
public sealed class PolicyGradient
{
    // The four moves, in the order of the table's columns.
    private static readonly string[] Arrows = ["↑", "→", "↓", "←"];
    private static readonly int[] RowStep = [-1, 0, 1, 0];
    private static readonly int[] ColStep = [0, 1, 0, -1];

    private readonly TracedGrid _world;
    private readonly int _start;
    private readonly int _goal;
    private readonly double _stepReward;
    private readonly double _goalReward;
    private readonly double _discount;
    private readonly double _learningRate;
    private readonly bool _useBaseline;
    private readonly Prng _prng;
    private readonly Tracer _t;
    private readonly double[][] _preference;
    private double _baseline; // the average of the returns seen in earlier episodes
    private int _seen; // how many returns that average is over
    private readonly int[] _rowOf;
    private readonly TracedGrid _table;
    private readonly int[][] _shown; // the percentages the table shows
    private readonly int[] _shownArrow;

    public PolicyGradient(TracedGrid world, int start, int goal, double stepReward, double goalReward,
        double discount, double learningRate, bool useBaseline, Prng prng, Tracer t)
    {
        _world = world;
        _start = start;
        _goal = goal;
        _stepReward = stepReward;
        _goalReward = goalReward;
        _discount = discount;
        _learningRate = learningRate;
        _useBaseline = useBaseline;
        _prng = prng;
        _t = t;
        _preference = new double[world.Size][];
        _shown = new int[world.Size][];
        _shownArrow = new int[world.Size];
        // The table has a row for every cell in which the agent has a choice to make.
        _rowOf = new int[world.Size];
        var labels = new List<string>();
        for (int cell = 0; cell < world.Size; cell++)
        {
            _preference[cell] = new double[4];
            _shown[cell] = [-1, -1, -1, -1];
            _shownArrow[cell] = -1;
            _rowOf[cell] = -1;
            if (cell != goal && !world.IsWall(world.Row(cell), world.Col(cell)))
            {
                _rowOf[cell] = labels.Count;
                labels.Add($"{world.Row(cell)},{world.Col(cell)}");
            }
        }
        _table = t.Table("policy", labels, Arrows);
        world.MarkCell(goal, "target");
    }

    /// <summary>Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow.</summary>
    public static double[] Softmax(double[] preferences)
    {
        double top = preferences[0];
        foreach (double value in preferences)
        {
            if (value > top)
            {
                top = value;
            }
        }
        double[] weights = new double[preferences.Length];
        double total = 0.0;
        for (int move = 0; move < preferences.Length; move++)
        {
            weights[move] = Fmath.Exp(preferences[move] - top);
            total += weights[move];
        }
        for (int move = 0; move < weights.Length; move++)
        {
            weights[move] /= total;
        }
        return weights;
    }

    /// <summary>The move whose slice of [0, 1) contains u, the slices being as wide as the probabilities.</summary>
    public static int Sample(double[] probabilities, double u)
    {
        double edge = 0.0;
        for (int move = 0; move < probabilities.Length - 1; move++)
        {
            edge += probabilities[move];
            if (u < edge)
            {
                return move;
            }
        }
        return probabilities.Length - 1;
    }

    /// <summary>The return after each step: its reward plus the discounted return of the rest of the episode.</summary>
    public static double[] ReturnsOf(IReadOnlyList<double> rewards, double discount)
    {
        double[] result = new double[rewards.Count];
        double after = 0.0;
        for (int step = rewards.Count - 1; step >= 0; step--)
        {
            after = rewards[step] + discount * after;
            result[step] = after;
        }
        return result;
    }

    /// <summary>A probability as a whole number of percent, rounded to the nearest.</summary>
    private static int Percent(double probability) => (int)(probability * 100.0 + 0.5);

    /// <summary>A value rounded to two decimal places, for showing.</summary>
    private static double TwoPlaces(double value)
    {
        if (value < 0)
        {
            return -(int)(-value * 100.0 + 0.5) / 100.0;
        }
        return (int)(value * 100.0 + 0.5) / 100.0;
    }

    /// <summary>The position of the largest value, the first of them if several are equal.</summary>
    private static int BestOf(double[] values)
    {
        int best = 0;
        for (int move = 1; move < values.Length; move++)
        {
            if (values[move] > values[best])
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

    /// <summary>
    /// Walk from the start, sampling every move from the policy, until the goal or the step limit.
    /// Returns the cells stood in, the moves made there and the rewards they earned.
    /// </summary>
    private (List<int> Cells, List<int> Moves, List<double> Rewards) RunEpisode(int maxSteps)
    {
        var cells = new List<int>();
        var moves = new List<int>();
        var rewards = new List<double>();
        int cell = _start;
        _world.MarkCell(cell, "active");
        while (cell != _goal && moves.Count < maxSteps)
        {
            int move = Sample(Softmax(_preference[cell]), _prng.NextDouble());
            int arrived = After(cell, move);
            cells.Add(cell);
            moves.Add(move);
            rewards.Add(_stepReward + (arrived == _goal ? _goalReward : 0.0));
            if (arrived != cell)
            {
                _world.MarkCell(cell, "idle");
                _world.MarkCell(arrived, "active");
            }
            cell = arrived;
        }
        _world.MarkCell(cell, cell == _goal ? "target" : "idle");
        return (cells, moves, rewards);
    }

    /// <summary>
    /// The REINFORCE update. For every step of the episode, move the preferences of its cell along the
    /// gradient of log(probability of the move made), scaled by the return that followed, less the baseline.
    /// </summary>
    private void LearnFrom(List<int> cells, List<int> moves, List<double> rewards)
    {
        double[] returns = ReturnsOf(rewards, _discount);
        double baseline = _useBaseline ? _baseline : 0.0;
        for (int step = 0; step < moves.Count; step++)
        {
            int cell = cells[step];
            double[] probabilities = Softmax(_preference[cell]);
            double signal = returns[step] - baseline;
            for (int move = 0; move < 4; move++)
            {
                // d log p(made) / d preference(move) is 1 - p for the move made and -p for the others.
                double gradient = (move == moves[step] ? 1.0 : 0.0) - probabilities[move];
                _preference[cell][move] += _learningRate * signal * gradient;
            }
        }
        foreach (double value in returns)
        {
            _seen++;
            _baseline += (value - _baseline) / _seen;
        }
    }

    /// <summary>Bring the table of probabilities and the arrows on the grid up to date.</summary>
    private void Show()
    {
        for (int cell = 0; cell < _world.Size; cell++)
        {
            if (_rowOf[cell] == -1)
            {
                continue;
            }
            double[] probabilities = Softmax(_preference[cell]);
            for (int move = 0; move < 4; move++)
            {
                if (Percent(probabilities[move]) != _shown[cell][move])
                {
                    _shown[cell][move] = Percent(probabilities[move]);
                    _table.Set(_rowOf[cell], move, _shown[cell][move]);
                }
            }
            int likeliest = BestOf(probabilities);
            if (likeliest != _shownArrow[cell])
            {
                _shownArrow[cell] = likeliest;
                _world.SetText(_world.Row(cell), _world.Col(cell), Arrows[likeliest]);
            }
        }
    }

    /// <summary>
    /// Run the episodes. The first is shown move by move; after that the table is brought up to date after
    /// episodes 4, 16, 64 and so on, and the chart gets the average return of every `chartEvery` episodes.
    /// </summary>
    public void Train(int episodes, int maxSteps, int chartEvery)
    {
        TracedPlot chart = _t.Plot("return", ["average return"], "episode", "return per episode");
        Show();
        int nextReport = 1;
        double total = 0.0;
        _t.Set("episode", 1);
        for (int episode = 1; episode <= episodes; episode++)
        {
            var (cells, moves, rewards) = RunEpisode(maxSteps);
            foreach (double reward in rewards)
            {
                total += reward;
            }
            if (episode == 1)
            {
                _t.Note($"The episode ended after {moves.Count} moves. Now every move made is pushed up or down "
                    + "by the return that followed it");
            }
            LearnFrom(cells, moves, rewards);
            _t.Resume(); // if it was paused: what follows is recorded
            if (episode % chartEvery == 0)
            {
                chart.Add("average return", episode, total / chartEvery);
                total = 0.0;
            }
            if (episode == nextReport || episode == episodes)
            {
                _t.Set("episode", episode);
                if (_useBaseline)
                {
                    _t.Set("baseline", TwoPlaces(_baseline));
                }
                Show();
                if (episode == 1 && episodes > 1)
                {
                    _t.Note("Later episodes repeat exactly this. From here on the table is brought up to date "
                        + "after episodes 4, 16, 64 and so on");
                }
                nextReport = 4 * nextReport;
            }
            if (episode < episodes)
            {
                _t.Pause(); // the next episode runs, but its moves are not recorded
            }
        }
    }

    /// <summary>Follow the likeliest move from the start until the goal. Returns the cells passed through.</summary>
    public List<int> LikeliestPath()
    {
        List<int> path = [_start];
        bool[] onPath = new bool[_world.Size];
        int cell = _start;
        while (cell != _goal)
        {
            onPath[cell] = true;
            _world.MarkCell(cell, "path");
            int move = BestOf(Softmax(_preference[cell]));
            _table.Mark(_rowOf[cell], move, "path");
            cell = After(cell, move);
            if (onPath[cell])
            {
                _t.Note("The likeliest moves from the start never reach the goal");
                return path;
            }
            path.Add(cell);
        }
        _t.Note($"The likeliest moves from the start reach the goal in {path.Count - 1} steps");
        return path;
    }

    private static int CellAt(TracedGrid world, JsonElement position) =>
        world.Cell(position[0].GetInt32(), position[1].GetInt32());

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Agent");
        t.Legend("target", "Goal");
        t.Legend("path", "Likeliest moves");
        TracedGrid world = t.Grid("world", input.GetProperty("world"));
        var agent = new PolicyGradient(world, CellAt(world, input.GetProperty("start")),
            CellAt(world, input.GetProperty("goal")), input.GetProperty("step_reward").GetDouble(),
            input.GetProperty("goal_reward").GetDouble(), input.GetProperty("discount").GetDouble(),
            input.GetProperty("learning_rate").GetDouble(), input.GetProperty("baseline").GetBoolean(),
            new Prng(input.GetProperty("seed").GetUInt64()), t);
        agent.Train(input.GetProperty("episodes").GetInt32(), input.GetProperty("max_steps").GetInt32(),
            input.GetProperty("chart_every").GetInt32());
        agent.LikeliestPath();
    }
}
