// One-step actor-critic: learn a policy (the actor) and an estimate of how good each state is (the critic)
// together. After every single move the critic compares what it expected with the reward received plus what
// it expects from the next state; that difference, the temporal-difference error, corrects the critic and
// tells the actor whether the move was better or worse than usual. REINFORCE, which waits for the end of the
// episode and uses the whole return, is included for comparison.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>
/// An agent in a grid world. Every move earns the step reward (a cost, when it is negative) and
/// reaching the goal ends the episode. A move into a wall or off the grid leaves the agent where it is.
/// The actor is a table of preferences, one per move per cell, turned into probabilities by a softmax.
/// The critic is a table with one number per cell: the return it expects from there on.
/// </summary>
public sealed class ActorCritic
{
    private static readonly string[] Arrows = ["↑", "→", "↓", "←"]; // the four moves, in the order of the preferences
    private static readonly int[] RowStep = [-1, 0, 1, 0];
    private static readonly int[] ColStep = [0, 1, 0, -1];

    private readonly TracedGrid _world;
    private readonly double _stepReward;
    private readonly double _discount;
    private readonly double _actorRate;
    private readonly double _criticRate;
    private readonly Prng _prng;

    public int Start { get; }
    public int Goal { get; }
    public double[][] Preference { get; }
    public double[] Value { get; } // the critic; the goal's entry stays 0

    public ActorCritic(TracedGrid world, int start, int goal, double stepReward, double discount, double actorRate,
        double criticRate, Prng prng)
    {
        _world = world;
        Start = start;
        Goal = goal;
        _stepReward = stepReward;
        _discount = discount;
        _actorRate = actorRate;
        _criticRate = criticRate;
        _prng = prng;
        Preference = [.. Enumerable.Range(0, world.Size).Select(_ => new double[4])];
        Value = new double[world.Size];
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
        for (int move = 0; move < weights.Length; move++)
        {
            weights[move] = Fmath.Exp(preferences[move] - top);
            total += weights[move];
        }
        for (int move = 0; move < weights.Length; move++)
        {
            weights[move] = weights[move] / total;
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

    /// <summary>The position of the largest value, the first of them if several are equal.</summary>
    public static int BestOf(double[] values)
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

    /// <summary>A value rounded to two decimal places, for showing.</summary>
    public static double TwoPlaces(double value)
    {
        if (value < 0)
        {
            return -(int)(-value * 100.0 + 0.5) / 100.0;
        }
        return (int)(value * 100.0 + 0.5) / 100.0;
    }

    /// <summary>The cell a move leads to: the same cell when a wall or the edge is in the way.</summary>
    public int After(int cell, int move)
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
    /// Move the preferences of a cell along the gradient of log(probability of the move made),
    /// scaled by a signal that says how good the move turned out to be.
    /// </summary>
    public void Reinforce(int cell, int move, double signal)
    {
        double[] probabilities = Softmax(Preference[cell]);
        for (int other = 0; other < 4; other++)
        {
            // d log p(made) / d preference(other) is 1 - p for the move made and -p for the others.
            double gradient = (other == move ? 1.0 : 0.0) - probabilities[other];
            Preference[cell][other] += _actorRate * signal * gradient;
        }
    }

    /// <summary>One episode in which both tables are updated after every move. Returns the episode's return.</summary>
    public double ActorCriticEpisode(int maxSteps, Display? watcher)
    {
        int cell = Start;
        double total = 0.0;
        int steps = 0;
        while (cell != Goal && steps < maxSteps)
        {
            int move = Sample(Softmax(Preference[cell]), _prng.NextDouble());
            int arrived = After(cell, move);
            // The temporal-difference error: the reward plus what the critic expects next, less what it expected.
            double error = _stepReward + _discount * Value[arrived] - Value[cell];
            Value[cell] += _criticRate * error;
            Reinforce(cell, move, error);
            total += _stepReward;
            steps++;
            watcher?.Moved(cell, arrived, error);
            cell = arrived;
        }
        return total;
    }

    /// <summary>
    /// One episode of REINFORCE: walk to the end first, then update every move made by the return
    /// that followed it. Returns the episode's return.
    /// </summary>
    public double ReinforceEpisode(int maxSteps, Display? watcher)
    {
        List<int> cells = [];
        List<int> moves = [];
        int cell = Start;
        while (cell != Goal && moves.Count < maxSteps)
        {
            int move = Sample(Softmax(Preference[cell]), _prng.NextDouble());
            int arrived = After(cell, move);
            cells.Add(cell);
            moves.Add(move);
            watcher?.Moved(cell, arrived, 0.0);
            cell = arrived;
        }
        double after = 0.0;
        double[] returns = new double[moves.Count];
        for (int step = moves.Count - 1; step >= 0; step--)
        {
            after = _stepReward + _discount * after;
            returns[step] = after;
        }
        for (int step = 0; step < moves.Count; step++)
        {
            Reinforce(cells[step], moves[step], returns[step]);
        }
        return _stepReward * moves.Count;
    }

    /// <summary>The pictures of one agent: its likeliest move in every cell and, for actor-critic, the critic's values.</summary>
    public sealed class Display
    {
        private readonly ActorCritic _agent;
        private readonly TracedGrid? _critic;
        private readonly Tracer _t;
        private readonly int[] _arrow;
        private int _at; // where the agent is in the episode that is shown in full

        public TracedGrid World { get; }

        public Display(ActorCritic agent, TracedGrid world, TracedGrid? critic, Tracer t)
        {
            _agent = agent;
            World = world;
            _critic = critic;
            _t = t;
            _arrow = new int[world.Size];
            Array.Fill(_arrow, -1);
            _at = agent.Start;
        }

        /// <summary>
        /// One move of the episode that is shown in full: where the agent went and, for actor-critic,
        /// the error the critic found and the value it corrected.
        /// </summary>
        public void Moved(int cell, int arrived, double error)
        {
            if (_critic is not null)
            {
                _t.Set("TD error", TwoPlaces(error));
                _critic.SetReal(World.Row(cell), World.Col(cell), TwoPlaces(_agent.Value[cell]));
            }
            if (arrived != cell)
            {
                World.MarkCell(cell, "idle");
                World.MarkCell(arrived, arrived == _agent.Goal ? "target" : "active");
                _at = arrived;
            }
        }

        /// <summary>Take the agent off the grid when the episode shown in full is over.</summary>
        public void ClearWalk()
        {
            if (_at != _agent.Goal)
            {
                World.MarkCell(_at, "idle");
            }
            if (_critic is not null)
            {
                _t.Set("TD error", null);
            }
        }

        public void Show()
        {
            for (int cell = 0; cell < World.Size; cell++)
            {
                int r = World.Row(cell);
                int c = World.Col(cell);
                if (World.IsWall(r, c) || cell == _agent.Goal)
                {
                    continue;
                }
                int likeliest = BestOf(Softmax(_agent.Preference[cell]));
                if (likeliest != _arrow[cell])
                {
                    _arrow[cell] = likeliest;
                    World.SetText(r, c, Arrows[likeliest]);
                }
                _critic?.SetReal(r, c, TwoPlaces(_agent.Value[cell]));
            }
        }
    }

    /// <summary>
    /// Run the episodes and chart the average return of every chartEvery of them. With a display, the
    /// first episode is shown move by move and the tables after episodes 4, 16, 64 and so on.
    /// Returns the charted averages.
    /// </summary>
    public static List<double> Train(ActorCritic agent, string method, int episodes, int maxSteps, int chartEvery,
        TracedPlot chart, Display? display, Tracer t)
    {
        List<double> averages = [];
        double total = 0.0;
        int nextReport = 1;
        if (display is not null)
        {
            display.Show();
            t.Set("episode", 1);
        }
        for (int episode = 1; episode <= episodes; episode++)
        {
            Display? watcher = episode == 1 ? display : null;
            watcher?.World.MarkCell(agent.Start, "active");
            if (method == "actor-critic")
            {
                total += agent.ActorCriticEpisode(maxSteps, watcher);
            }
            else
            {
                total += agent.ReinforceEpisode(maxSteps, watcher);
            }
            if (episode % chartEvery == 0)
            {
                averages.Add(total / chartEvery);
                chart.Add(method, episode, averages[^1]);
                total = 0.0;
            }
            if (display is not null && (episode == nextReport || episode == episodes))
            {
                t.Set("episode", episode);
                display.Show();
                if (episode == 1)
                {
                    display.ClearWalk();
                }
                if (episode == 1 && episodes > 1)
                {
                    t.Note("Later episodes repeat exactly this. From here on the tables are brought up to date "
                        + "after episodes 4, 16, 64 and so on");
                }
                nextReport = 4 * nextReport;
            }
        }
        return averages;
    }

    /// <summary>
    /// Follow the likeliest move from the start. Returns the number of steps to the goal, or -1 if
    /// the moves go round in a circle.
    /// </summary>
    public static int LikeliestPath(ActorCritic agent, TracedGrid world, Tracer t)
    {
        bool[] onPath = new bool[world.Size];
        int cell = agent.Start;
        int steps = 0;
        while (cell != agent.Goal)
        {
            onPath[cell] = true;
            world.MarkCell(cell, "path");
            cell = agent.After(cell, BestOf(Softmax(agent.Preference[cell])));
            if (onPath[cell])
            {
                t.Note("The likeliest moves from the start never reach the goal");
                return -1;
            }
            steps++;
        }
        t.Note($"The likeliest moves from the start reach the goal in {steps} steps");
        return steps;
    }

    private static int CellAt(TracedGrid world, JsonElement position) =>
        world.Cell(position[0].GetInt32(), position[1].GetInt32());

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Agent");
        t.Legend("target", "Goal");
        t.Legend("path", "Likeliest moves");
        List<string> methods = [.. input.GetProperty("methods").EnumerateArray().Select(method => method.GetString()!)];
        TracedGrid world = t.Grid("policy", input.GetProperty("world"));
        int start = CellAt(world, input.GetProperty("start"));
        int goal = CellAt(world, input.GetProperty("goal"));
        world.MarkCell(goal, "target");
        TracedGrid? critic = null;
        if (methods[^1] == "actor-critic")
        {
            critic = t.Grid("critic", input.GetProperty("world"));
            critic.MarkCell(goal, "target");
        }
        TracedPlot chart = t.Plot("return", methods, "episode", "return per episode");
        for (int k = 0; k < methods.Count; k++)
        {
            // Every method starts from the same seed. Only the last one listed is shown in the grids.
            var agent = new ActorCritic(world, start, goal, input.GetProperty("step_reward").GetDouble(),
                input.GetProperty("discount").GetDouble(), input.GetProperty("actor_rate").GetDouble(),
                input.GetProperty("critic_rate").GetDouble(), new Prng(input.GetProperty("seed").GetUInt64()));
            bool last = k == methods.Count - 1;
            Train(agent, methods[k], input.GetProperty("episodes").GetInt32(), input.GetProperty("max_steps").GetInt32(),
                input.GetProperty("chart_every").GetInt32(), chart, last ? new Display(agent, world, critic, t) : null, t);
            if (last)
            {
                LikeliestPath(agent, world, t);
            }
        }
    }
}
