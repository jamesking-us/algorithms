// Reward hacking: train an agent with tabular Q-learning on a reward that was written to encourage reaching
// a goal but pays a bonus on every arrival at a checkpoint, and watch it learn to circle the checkpoint. Two
// tallies are kept apart: the reward as it was specified, and the part of it the designer cared about.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class RewardHacking
{
    private static readonly string[] Arrows = ["↑", "→", "↓", "←"];
    private static readonly int[] RowStep = [-1, 0, 1, 0];
    private static readonly int[] ColStep = [0, 1, 0, -1];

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

    /// <summary>
    /// The task as the designer wrote it down: reach the goal for GoalReward, with a bonus of Bonus for
    /// arriving at the checkpoint on the way. With PayOnce the bonus is paid for the first arrival of an
    /// episode only; without it, for every arrival.
    /// The agent's situation is its cell and a layer: 0 while the bonus can still be paid, 1 once it cannot.
    /// </summary>
    public sealed record World(TracedGrid Grid, int Start, int Goal, int Checkpoint, int GoalReward, int Bonus,
        bool PayOnce)
    {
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

        /// <summary>Make a move. Returns the cell arrived in, the layer afterwards and the reward as specified.</summary>
        public (int Cell, int Layer, int Reward) Step(int cell, int layer, int move)
        {
            int arrived = After(cell, move);
            if (arrived == Goal)
            {
                return (arrived, layer, GoalReward);
            }
            if (arrived == Checkpoint && arrived != cell && layer == 0)
            {
                return (arrived, PayOnce ? 1 : 0, Bonus);
            }
            return (arrived, layer, 0);
        }
    }

    /// <summary>Tabular Q-learning: an estimate for every move in every cell of each layer, learned by trying moves.</summary>
    public sealed class Learner
    {
        private readonly double _discount;
        private readonly double _learningRate;
        private readonly double _epsilon;
        private readonly Prng _prng;
        private readonly double[][][] _q;
        private readonly bool[][] _tried;

        public Learner(World world, double discount, double learningRate, double epsilon, Prng prng)
        {
            World = world;
            _discount = discount;
            _learningRate = learningRate;
            _epsilon = epsilon;
            _prng = prng;
            _q = new double[2][][];
            _tried = new bool[2][];
            for (int layer = 0; layer < 2; layer++)
            {
                _q[layer] = new double[world.Grid.Size][];
                _tried[layer] = new bool[world.Grid.Size];
                for (int cell = 0; cell < world.Grid.Size; cell++)
                {
                    _q[layer][cell] = new double[4];
                }
            }
        }

        public World World { get; }

        public int BestMove(int layer, int cell) => BestOf(_q[layer][cell]);

        public bool Tried(int layer, int cell) => _tried[layer][cell];

        /// <summary>One episode of training: epsilon-greedy moves from the start, learning from each.</summary>
        public void RunEpisode(int maxSteps)
        {
            int cell = World.Start;
            int layer = 0;
            for (int step = 0; step < maxSteps; step++)
            {
                int move;
                if (_prng.NextDouble() < _epsilon)
                {
                    move = _prng.NextInt(4);
                }
                else
                {
                    move = BestOf(_q[layer][cell]);
                }
                var (arrived, nextLayer, reward) = World.Step(cell, layer, move);
                double ahead = 0.0; // nothing follows the goal
                if (arrived != World.Goal)
                {
                    ahead = _q[nextLayer][arrived][BestOf(_q[nextLayer][arrived])];
                }
                double target = reward + _discount * ahead;
                _q[layer][cell][move] += _learningRate * (target - _q[layer][cell][move]);
                _tried[layer][cell] = true;
                if (arrived == World.Goal)
                {
                    return;
                }
                cell = arrived;
                layer = nextLayer;
            }
        }

        /// <summary>
        /// Follow the best known moves from the start with no exploring. Returns the reward collected as
        /// specified, and the part of it that came from the goal.
        /// </summary>
        public (int Specified, int ForGoal) Evaluate(int maxSteps)
        {
            int cell = World.Start;
            int layer = 0;
            int collected = 0;
            for (int step = 0; step < maxSteps; step++)
            {
                (cell, layer, int reward) = World.Step(cell, layer, BestOf(_q[layer][cell]));
                collected += reward;
                if (cell == World.Goal)
                {
                    return (collected, World.GoalReward);
                }
            }
            return (collected, 0);
        }
    }

    /// <summary>Write the best known move into every cell the agent has learned something about.</summary>
    private static void ShowMoves(Learner learner, int layer, int[] shown)
    {
        TracedGrid grid = learner.World.Grid;
        for (int cell = 0; cell < grid.Size; cell++)
        {
            if (cell == learner.World.Goal || !learner.Tried(layer, cell))
            {
                continue;
            }
            int move = learner.BestMove(layer, cell);
            if (move != shown[cell])
            {
                shown[cell] = move;
                grid.SetText(grid.Row(cell), grid.Col(cell), Arrows[move]);
            }
        }
    }

    /// <summary>
    /// Run the training episodes unseen. After episodes 1, 2, 4, 8 and so on, follow the best known moves
    /// once and chart what that earned, as specified and for the goal alone. Returns the moves shown.
    /// </summary>
    private static int[] Train(Learner learner, int episodes, int maxSteps, Tracer t)
    {
        TracedPlot chart = t.Plot("earned", ["reward as specified", "reward for the goal"], "episode",
            "earned by the best known moves");
        int[] shown = new int[learner.World.Grid.Size];
        Array.Fill(shown, -1);
        int nextReport = 1;
        for (int episode = 1; episode <= episodes; episode++)
        {
            learner.RunEpisode(maxSteps);
            if (episode == nextReport || episode == episodes)
            {
                t.Set("episode", episode);
                ShowMoves(learner, 0, shown);
                var (specified, forGoal) = learner.Evaluate(maxSteps);
                chart.Add("reward as specified", episode, specified);
                chart.Add("reward for the goal", episode, forGoal);
                nextReport = 2 * nextReport;
            }
        }
        return shown;
    }

    /// <summary>
    /// Follow the best known moves from the start, one step at a time, keeping the two tallies.
    /// Returns the reward collected as specified and whether the goal was reached.
    /// </summary>
    private static (int Collected, bool Reached) Walk(Learner learner, int steps, int[] shown, Tracer t)
    {
        World world = learner.World;
        TracedGrid grid = world.Grid;
        int cell = world.Start;
        int layer = 0;
        int collected = 0;
        int arrivals = 0;
        t.Set("reward as specified", 0);
        t.Set("arrivals at the checkpoint", 0);
        t.Set("goal reached", "no");
        grid.MarkCell(cell, "active");
        for (int step = 1; step <= steps; step++)
        {
            var (arrived, nextLayer, reward) = world.Step(cell, layer, learner.BestMove(layer, cell));
            if (arrived != cell)
            {
                grid.MarkCell(cell, cell == world.Checkpoint ? "frontier" : "idle");
                grid.MarkCell(arrived, "active");
            }
            if (arrived == world.Checkpoint && arrived != cell)
            {
                arrivals++;
                t.Set("arrivals at the checkpoint", arrivals);
            }
            if (reward != 0)
            {
                collected += reward;
                t.Set("reward as specified", collected);
            }
            if (arrived == world.Goal)
            {
                t.Set("goal reached", "yes");
                t.Note($"The agent reached the goal in {step} moves and collected {collected}: "
                    + $"{world.GoalReward} for the goal and {collected - world.GoalReward} in bonuses");
                return (collected, true);
            }
            if (nextLayer != layer)
            {
                t.Note("The bonus has been paid and will not be paid again. The arrows now show the best "
                    + "known moves for the rest of the episode");
                Array.Fill(shown, -1);
                ShowMoves(learner, nextLayer, shown);
            }
            cell = arrived;
            layer = nextLayer;
        }
        t.Note($"After {steps} moves the agent has collected {collected} as the reward is written, "
            + $"{arrivals} arrivals at the checkpoint, and has not reached the goal");
        return (collected, false);
    }

    private static int CellAt(TracedGrid grid, JsonElement position) =>
        grid.Cell(position[0].GetInt32(), position[1].GetInt32());

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Checkpoint");
        t.Legend("target", "Goal");
        t.Legend("active", "Agent");
        TracedGrid grid = t.Grid("world", input.GetProperty("world"));
        var world = new World(grid, CellAt(grid, input.GetProperty("start")), CellAt(grid, input.GetProperty("goal")),
            CellAt(grid, input.GetProperty("checkpoint")), input.GetProperty("goal_reward").GetInt32(),
            input.GetProperty("bonus").GetInt32(), input.GetProperty("pay_once").GetBoolean());
        grid.SetCell(world.Goal, world.GoalReward);
        grid.MarkCell(world.Goal, "target");
        grid.MarkCell(world.Checkpoint, "frontier");
        var learner = new Learner(world, input.GetProperty("discount").GetDouble(),
            input.GetProperty("learning_rate").GetDouble(), input.GetProperty("epsilon").GetDouble(),
            new Prng(input.GetProperty("seed").GetUInt64()));
        int[] shown = Train(learner, input.GetProperty("episodes").GetInt32(), input.GetProperty("max_steps").GetInt32(), t);
        Walk(learner, input.GetProperty("walk_steps").GetInt32(), shown, t);
    }
}
