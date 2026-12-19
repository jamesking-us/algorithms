// Imitation learning: copy an expert instead of learning from reward. Behaviour cloning records what the
// expert does in the states the expert visits and plays that back; a state the expert never showed gets a
// default move. DAgger (dataset aggregation) then runs the learner itself, asks the expert what it would
// have done in every state the learner reached, adds those answers to the table and repeats.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class ImitationLearning
{
    private static readonly string[] Arrows = ["↑", "→", "↓", "←"]; // the four moves, in the order they are tried
    private static readonly int[] RowStep = [-1, 0, 1, 0];
    private static readonly int[] ColStep = [0, 1, 0, -1];
    private const int Down = 2;

    /// <summary>
    /// A grid with a start and a goal. A move into a wall or off the grid leaves the agent where it is.
    /// The floor slopes: when the learner acts, with a fixed probability it slides one cell down instead
    /// of making its move. The expert's own demonstrations never slip.
    /// </summary>
    public sealed class World
    {
        private readonly double _slip;
        private readonly Prng _prng;
        private readonly int[] _distance;

        public TracedGrid Grid { get; }
        public int Start { get; }
        public int Goal { get; }

        public World(TracedGrid grid, int start, int goal, double slip, Prng prng)
        {
            Grid = grid;
            Start = start;
            Goal = goal;
            _slip = slip;
            _prng = prng;
            // The expert knows the map: it heads for the goal by the shortest way from wherever it is.
            _distance = new int[grid.Size];
            Array.Fill(_distance, -1);
            _distance[goal] = 0;
            List<int> queue = [goal];
            int head = 0;
            while (head < queue.Count) // breadth-first search outwards from the goal
            {
                int cell = queue[head];
                head++;
                for (int move = 0; move < 4; move++)
                {
                    int beside = After(cell, move);
                    if (_distance[beside] == -1)
                    {
                        _distance[beside] = _distance[cell] + 1;
                        queue.Add(beside);
                    }
                }
            }
        }

        /// <summary>The cell a move leads to: the same cell when a wall or the edge is in the way.</summary>
        public int After(int cell, int move)
        {
            int r = Grid.Row(cell) + RowStep[move];
            int c = Grid.Col(cell) + ColStep[move];
            if (r < 0 || r >= Grid.Rows || c < 0 || c >= Grid.Cols || Grid.IsWall(r, c))
            {
                return cell;
            }
            return Grid.Cell(r, c);
        }

        /// <summary>What the expert would do here: the first move that brings the goal one step closer.</summary>
        public int ExpertMove(int cell)
        {
            for (int move = 0; move < 4; move++)
            {
                if (_distance[After(cell, move)] < _distance[cell])
                {
                    return move;
                }
            }
            return 0; // only at the goal, or where the goal cannot be reached
        }

        /// <summary>The move actually made when the learner intends `move`: now and then it slides down instead.</summary>
        public int Slipped(int move)
        {
            double u = _prng.NextDouble();
            return u >= _slip ? move : Down;
        }

        public bool Open(int cell) => !Grid.IsWall(Grid.Row(cell), Grid.Col(cell));
    }

    /// <summary>
    /// A table from cells to moves, filled in only where the expert has been asked. Everywhere else the
    /// learner plays the default: the move that is the answer in the largest number of labelled cells.
    /// </summary>
    public sealed class Learner
    {
        private readonly World _world;
        private readonly TracedGrid _view;
        private readonly Tracer _t;
        private readonly int[] _shown;
        private int _default;

        public int[] Label { get; } // the expert's move for each cell it has labelled
        public int Queries { get; private set; } // how many times the expert has been asked

        public Learner(World world, TracedGrid view, Tracer t)
        {
            _world = world;
            _view = view;
            _t = t;
            Label = new int[world.Grid.Size];
            Array.Fill(Label, -1);
            _shown = new int[world.Grid.Size];
            Array.Fill(_shown, -1);
        }

        public int Move(int cell) => Label[cell] != -1 ? Label[cell] : _default;

        /// <summary>Add the expert's answer for one cell to the table.</summary>
        public void AskExpert(int cell)
        {
            Queries++;
            if (Label[cell] == -1)
            {
                Label[cell] = _world.ExpertMove(cell);
                _view.MarkCell(cell, "done");
            }
        }

        /// <summary>Retrain: work out the default move again and bring the picture up to date.</summary>
        public void Fit()
        {
            int[] counts = new int[4];
            foreach (int answer in Label)
            {
                if (answer != -1)
                {
                    counts[answer]++;
                }
            }
            _default = 0;
            for (int move = 1; move < 4; move++)
            {
                if (counts[move] > counts[_default])
                {
                    _default = move;
                }
            }
            TracedGrid grid = _world.Grid;
            for (int cell = 0; cell < grid.Size; cell++)
            {
                if (!_world.Open(cell) || cell == _world.Goal)
                {
                    continue;
                }
                if (Move(cell) != _shown[cell])
                {
                    _shown[cell] = Move(cell);
                    _view.SetText(grid.Row(cell), grid.Col(cell), Arrows[_shown[cell]]);
                }
            }
        }

        /// <summary>
        /// Behaviour cloning's data: the expert walks from the start to the goal and every cell it
        /// passes through is labelled with the move it made there.
        /// </summary>
        public void Demonstrate(int maxSteps)
        {
            int cell = _world.Start;
            int steps = 0;
            while (cell != _world.Goal && steps < maxSteps)
            {
                AskExpert(cell);
                cell = _world.After(cell, _world.ExpertMove(cell));
                steps++;
            }
        }

        /// <summary>
        /// One episode of the learner acting on its own table, with slips. Returns the cells it stood
        /// in and whether it reached the goal.
        /// </summary>
        public (List<int> Visited, bool Success) Walk(int maxSteps, bool shown)
        {
            int cell = _world.Start;
            List<int> visited = [];
            if (shown)
            {
                _view.MarkCell(cell, "active");
            }
            while (cell != _world.Goal && visited.Count < maxSteps)
            {
                visited.Add(cell);
                int arrived = _world.After(cell, _world.Slipped(Move(cell)));
                if (shown && arrived != cell)
                {
                    _view.MarkCell(cell, Label[cell] != -1 ? "done" : "idle");
                    _view.MarkCell(arrived, "active");
                }
                cell = arrived;
            }
            if (shown)
            {
                _view.MarkCell(cell, cell == _world.Goal ? "target" : Label[cell] != -1 ? "done" : "idle");
            }
            return (visited, cell == _world.Goal);
        }

        /// <summary>The share of `trials` episodes that reach the goal, in percent. The first can be shown move by move.</summary>
        public int SuccessRate(int trials, int maxSteps, bool shown)
        {
            int reached = 0;
            for (int trial = 0; trial < trials; trial++)
            {
                bool success = Walk(maxSteps, shown && trial == 0).Success;
                if (trial == 0 && shown)
                {
                    _t.Note($"The learner's first test walk {(success ? "reaches the goal" : "never reaches the goal")}");
                }
                reached += success ? 1 : 0;
            }
            return 100 * reached / trials;
        }
    }

    /// <summary>
    /// Clone the expert, then improve the table for `rounds` rounds: by DAgger (the learner walks, the
    /// expert labels where it went) or by cloning alone (the expert simply demonstrates again).
    /// Returns the success rate after cloning and after every round.
    /// </summary>
    public static List<int> Train(Learner learner, string method, int demos, int rounds, int rollouts, int trials,
        int maxSteps, TracedPlot chart, Tracer t)
    {
        for (int demo = 0; demo < demos; demo++)
        {
            learner.Demonstrate(maxSteps);
        }
        learner.Fit();
        List<int> rates = [];
        for (int round = 0; round <= rounds; round++)
        {
            if (round > 0)
            {
                for (int rollout = 0; rollout < rollouts; rollout++)
                {
                    if (method == "dagger")
                    {
                        foreach (int cell in learner.Walk(maxSteps, false).Visited)
                        {
                            learner.AskExpert(cell);
                        }
                    }
                    else
                    {
                        learner.Demonstrate(maxSteps);
                    }
                }
                learner.Fit();
            }
            t.Set("round", round);
            t.Set("expert queries", learner.Queries);
            t.Set("labelled cells", learner.Label.Count(answer => answer != -1));
            int rate = learner.SuccessRate(trials, maxSteps, round == 0 || round == rounds);
            rates.Add(rate);
            chart.Add("success", round, rate);
            t.Set("success %", rate);
        }
        return rates;
    }

    private static int CellAt(TracedGrid world, JsonElement position) =>
        world.Cell(position[0].GetInt32(), position[1].GetInt32());

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Labelled by the expert");
        t.Legend("active", "Learner");
        t.Legend("target", "Goal");
        TracedGrid grid = t.Grid("expert", input.GetProperty("world"));
        TracedGrid view = t.Grid("learner", input.GetProperty("world"));
        int start = CellAt(grid, input.GetProperty("start"));
        int goal = CellAt(grid, input.GetProperty("goal"));
        var world = new World(grid, start, goal, input.GetProperty("slip").GetDouble(),
            new Prng(input.GetProperty("seed").GetUInt64()));
        grid.MarkCell(goal, "target");
        view.MarkCell(goal, "target");
        for (int cell = 0; cell < grid.Size; cell++)
        {
            if (cell != goal && world.Open(cell))
            {
                grid.SetText(grid.Row(cell), grid.Col(cell), Arrows[world.ExpertMove(cell)]);
            }
        }
        TracedPlot chart = t.Plot("success rate", ["success"], "round", "walks that reach the goal, %");
        var learner = new Learner(world, view, t);
        string method = input.GetProperty("method").GetString()!;
        int rounds = input.GetProperty("rounds").GetInt32();
        List<int> rates = Train(learner, method, input.GetProperty("demos").GetInt32(), rounds,
            input.GetProperty("rollouts").GetInt32(), input.GetProperty("trials").GetInt32(),
            input.GetProperty("max_steps").GetInt32(), chart, t);
        if (rates[^1] == 100)
        {
            t.Note($"After {rounds} rounds every test walk reaches the goal");
        }
        else if (method == "dagger")
        {
            t.Note($"After {rounds} rounds {rates[^1]}% of the test walks reach the goal");
        }
        else
        {
            t.Note($"More demonstrations of the same path add nothing: still {rates[^1]}% after {rounds} rounds");
        }
    }
}
