// SARSA: learn how good every move is by following your own exploring policy, on a grid with a cliff.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>
/// An agent on a grid world with a cliff, and its estimate of every move in every cell.
/// Every move costs 1. A move off the grid leaves the agent where it is; a move onto the cliff
/// costs 100 and puts it back at the start. An episode ends at the goal.
/// </summary>
public sealed class Sarsa
{
    // The four moves, in the order of the table's columns.
    private static readonly string[] Arrows = ["↑", "→", "↓", "←"];
    private static readonly int[] RowStep = [-1, 0, 1, 0];
    private static readonly int[] ColStep = [0, 1, 0, -1];
    private const double StepReward = -1.0; // every move costs one
    private const double CliffReward = -100.0; // and stepping off the cliff a hundred, and back to the start

    private readonly TracedGrid _world;
    private readonly int _start;
    private readonly int _goal;
    private readonly bool[] _cliff;
    private readonly double _discount;
    private readonly double _learningRate;
    private readonly double _epsilon;
    private readonly Prng _prng;
    private readonly Tracer _t;
    private readonly int[] _rowOf;
    private readonly TracedGrid _table;

    /// <summary>The estimate of every move in every cell.</summary>
    public double[][] Q { get; }

    public Sarsa(TracedGrid world, int start, int goal, bool[] cliff, double discount, double learningRate,
        double epsilon, Prng prng, Tracer t)
    {
        _world = world;
        _start = start;
        _goal = goal;
        _cliff = cliff;
        _discount = discount;
        _learningRate = learningRate;
        _epsilon = epsilon;
        _prng = prng;
        _t = t;
        Q = new double[world.Size][];
        // The table has a row for every cell in which the agent has a choice to make.
        _rowOf = new int[world.Size];
        var labels = new List<string>();
        for (int cell = 0; cell < world.Size; cell++)
        {
            Q[cell] = new double[4];
            _rowOf[cell] = -1;
            if (cell != goal && !cliff[cell])
            {
                _rowOf[cell] = labels.Count;
                labels.Add($"{world.Row(cell)},{world.Col(cell)}");
            }
        }
        _table = t.Table("q", labels, Arrows);
        for (int cell = 0; cell < world.Size; cell++)
        {
            if (cliff[cell])
            {
                world.SetCell(cell, -100);
                world.MarkCell(cell, "rejected");
            }
        }
        world.MarkCell(goal, "target");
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

    /// <summary>The cell a move leads to: the same cell when the edge is in the way.</summary>
    private int After(int cell, int move)
    {
        int r = _world.Row(cell) + RowStep[move];
        int c = _world.Col(cell) + ColStep[move];
        if (r < 0 || r >= _world.Rows || c < 0 || c >= _world.Cols)
        {
            return cell;
        }
        return _world.Cell(r, c);
    }

    /// <summary>Epsilon-greedy: mostly the best move known so far, but now and then a random one.</summary>
    private int Choose(int cell)
    {
        if (_prng.NextDouble() < _epsilon)
        {
            _t.Note("A random move this time, to explore");
            return _prng.NextInt(4);
        }
        return BestOf(Q[cell]);
    }

    /// <summary>
    /// Walk from the start to the goal or the step limit, learning from every move. Returns the rewards collected.
    /// Only the first `shownSteps` moves are recorded.
    /// </summary>
    private double RunEpisode(int maxSteps, int shownSteps)
    {
        int cell = _start;
        _world.MarkCell(cell, "active");
        int move = Choose(cell);
        double total = 0.0;
        int steps = 0;
        while (cell != _goal && steps < maxSteps)
        {
            if (steps == shownSteps)
            {
                _world.MarkCell(cell, "idle");
                _t.Note("The rest of this episode runs without being shown");
                _t.Pause();
            }
            _table.Mark(_rowOf[cell], move, "active");
            int arrived = After(cell, move);
            double reward = StepReward;
            if (_cliff[arrived])
            {
                reward = CliffReward;
                _t.Note("Over the edge of the cliff: -100, and back to the start");
                arrived = _start;
            }
            total += reward;
            steps++;
            if (arrived != cell)
            {
                _world.MarkCell(cell, "idle");
                if (arrived != _goal)
                {
                    _world.MarkCell(arrived, "active");
                }
            }

            // The next move is chosen now, by the same exploring rule, and the update looks at it:
            // state, action, reward, state, action.
            int following = 0;
            double ahead = 0.0;
            if (arrived != _goal)
            {
                following = Choose(arrived);
                ahead = Q[arrived][following];
            }
            double target = reward + _discount * ahead;
            double before = Q[cell][BestOf(Q[cell])];
            Q[cell][move] += _learningRate * (target - Q[cell][move]);
            _table.SetReal(_rowOf[cell], move, Q[cell][move]);
            if (Q[cell][BestOf(Q[cell])] != before)
            {
                _world.SetReal(_world.Row(cell), _world.Col(cell), Q[cell][BestOf(Q[cell])]);
            }
            _table.Mark(_rowOf[cell], move, "idle");
            cell = arrived;
            move = following;
        }
        if (cell != _goal)
        {
            _world.MarkCell(cell, "idle");
        }
        return total;
    }

    /// <summary>Bring both tables up to date, given the estimates they showed last.</summary>
    private void ShowChanges(double[][] shown)
    {
        for (int cell = 0; cell < _world.Size; cell++)
        {
            if (_rowOf[cell] == -1)
            {
                continue;
            }
            for (int move = 0; move < 4; move++)
            {
                if (Q[cell][move] != shown[cell][move])
                {
                    _table.SetReal(_rowOf[cell], move, Q[cell][move]);
                }
            }
            double worth = Q[cell][BestOf(Q[cell])];
            if (worth != shown[cell][BestOf(shown[cell])])
            {
                _world.SetReal(_world.Row(cell), _world.Col(cell), worth);
            }
        }
    }

    private static double[][] CopyOf(double[][] rows) => rows.Select(row => (double[])row.Clone()).ToArray();

    /// <summary>
    /// Run the episodes. The first `shownSteps` moves are shown one by one, the rest only by what they changed.
    /// The tables are brought up to date after episodes 1, 8 and 64, and after the last one. The
    /// chart shows the average reward of every ten episodes.
    /// </summary>
    public void Learn(int episodes, int maxSteps, int shownSteps)
    {
        TracedPlot chart = _t.Plot("reward", ["reward"], "episode", "reward per episode");
        double[][] shown = CopyOf(Q);
        int nextReport = 1;
        double total = 0.0;
        _t.Set("episode", 1);
        for (int episode = 1; episode <= episodes; episode++)
        {
            total += RunEpisode(maxSteps, shownSteps);
            _t.Resume();
            if (episode % 10 == 0)
            {
                chart.Add("reward", episode, total / 10);
                total = 0.0;
            }
            if (episode == nextReport || episode == episodes)
            {
                _t.Set("episode", episode);
                ShowChanges(shown);
                shown = CopyOf(Q);
                if (episode == 1)
                {
                    _t.Note("From here on the tables are brought up to date after episodes 8 and 64 and at the end");
                }
                nextReport = 8 * nextReport;
            }
            _t.Pause(); // the next episode runs, but its steps are not recorded
        }
        _t.Resume();
    }

    /// <summary>Follow the best known move from the start until the goal. Returns the cells passed through.</summary>
    public List<int> GreedyPath()
    {
        var path = new List<int> { _start };
        var onPath = new bool[_world.Size];
        int cell = _start;
        while (cell != _goal)
        {
            onPath[cell] = true;
            _world.MarkCell(cell, "path");
            int move = BestOf(Q[cell]);
            _table.Mark(_rowOf[cell], move, "path");
            cell = After(cell, move);
            if (_cliff[cell])
            {
                _t.Note("The best known moves from the start lead over the cliff: not enough has been learned yet");
                return path;
            }
            if (onPath[cell])
            {
                _t.Note("The best known moves from the start go round in a circle: not enough has been learned yet");
                return path;
            }
            path.Add(cell);
        }
        _t.Note($"The best known moves from the start reach the goal in {path.Count - 1} steps");
        return path;
    }

    private static int CellAt(TracedGrid world, JsonElement position) =>
        world.Cell(position[0].GetInt32(), position[1].GetInt32());

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid world = t.Grid("world", input.GetProperty("world"));
        var cliff = new bool[world.Size];
        foreach (JsonElement place in input.GetProperty("cliff").EnumerateArray())
        {
            cliff[CellAt(world, place)] = true;
        }
        var agent = new Sarsa(world, CellAt(world, input.GetProperty("start")), CellAt(world, input.GetProperty("goal")),
            cliff, input.GetProperty("discount").GetDouble(), input.GetProperty("learning_rate").GetDouble(),
            input.GetProperty("epsilon").GetDouble(), new Prng((ulong)input.GetProperty("seed").GetInt64()), t);
        agent.Learn(input.GetProperty("episodes").GetInt32(), input.GetProperty("max_steps").GetInt32(),
            input.GetProperty("shown_steps").GetInt32());
        agent.GreedyPath();
    }
}
