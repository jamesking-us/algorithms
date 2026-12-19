// Dyna-Q: Q-learning that also learns a model of the world and practises on it. After every real move the agent
// updates its value of that move (as Q-learning does) and records in its model where the move led and what it
// earned. Then it makes n planning updates: each picks a move it has made before, at random, asks the model what
// happens, and applies the same Q-learning update as if the move had been made again. With n = 0 this is plain
// Q-learning; with more planning, news of the goal spreads back through the maze in fewer real episodes.
//
// The model is only as good as its experience: when the maze changes, the model keeps describing the old maze
// until a real move into the new wall corrects it. Several agents with different n run side by side on the same
// maze; one of them is drawn.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class DynaQ
{
    private static readonly string[] Arrows = ["↑", "→", "↓", "←"]; // the four moves, in the model table's column order
    private static readonly int[] RowStep = [-1, 0, 1, 0];
    private static readonly int[] ColStep = [0, 1, 0, -1];

    /// <summary>
    /// The true world: open cells and walls, some of which can change. A move into a wall or off the grid leaves
    /// the agent where it is. Reaching the goal earns 1 and ends the episode; every other move earns 0.
    /// </summary>
    private sealed class Maze
    {
        public Maze(TracedGrid grid, int start, int goal, List<int> closed)
        {
            Grid = grid;
            Start = start;
            Goal = goal;
            Closed = new bool[grid.Size];
            foreach (int cell in closed)
            {
                Closed[cell] = true;
            }
        }

        public TracedGrid Grid { get; }
        public int Start { get; }
        public int Goal { get; }
        public bool[] Closed { get; } // walls that are not walls of the grid itself and may open

        public bool Blocked(int r, int c)
        {
            if (r < 0 || r >= Grid.Rows || c < 0 || c >= Grid.Cols)
            {
                return true;
            }
            return Grid.IsWall(r, c) || Closed[Grid.Cell(r, c)];
        }

        public (double Reward, int After) Step(int cell, int move)
        {
            int r = Grid.Row(cell) + RowStep[move];
            int c = Grid.Col(cell) + ColStep[move];
            int after = Blocked(r, c) ? cell : Grid.Cell(r, c);
            return (after == Goal ? 1.0 : 0.0, after);
        }

        /// <summary>The fewest moves from the start to the goal, by breadth-first search.</summary>
        public int Shortest()
        {
            int[] distance = Enumerable.Repeat(-1, Grid.Size).ToArray();
            distance[Start] = 0;
            var frontier = new List<int> { Start };
            int head = 0;
            while (head < frontier.Count)
            {
                int cell = frontier[head];
                head++;
                for (int move = 0; move < 4; move++)
                {
                    int after = Step(cell, move).After;
                    if (distance[after] == -1)
                    {
                        distance[after] = distance[cell] + 1;
                        frontier.Add(after);
                    }
                }
            }
            return distance[Goal];
        }
    }

    /// <summary>Q values for every move in every cell, a model of the moves made so far, and its own random numbers.</summary>
    private sealed class Agent(Maze maze, int planning, double alpha, double gamma, double epsilon, Prng prng)
    {
        public Maze Maze { get; } = maze;
        public double[,] Q { get; } = new double[maze.Grid.Size, 4];
        public (double Reward, int After)?[,] Model { get; } = new (double, int)?[maze.Grid.Size, 4];
        public List<(int Cell, int Move)> Seen { get; } = []; // the moves in the model, in the order first made

        /// <summary>The moves with the highest Q value in a cell.</summary>
        public List<int> Greedy(int cell)
        {
            double best = Q[cell, 0];
            for (int move = 1; move < 4; move++)
            {
                best = Math.Max(best, Q[cell, move]);
            }
            var moves = new List<int>();
            for (int move = 0; move < 4; move++)
            {
                if (Q[cell, move] == best)
                {
                    moves.Add(move);
                }
            }
            return moves;
        }

        /// <summary>Epsilon-greedy: usually a best move (ties broken at random), sometimes any move.</summary>
        public int Choose(int cell)
        {
            if (prng.NextDouble() < epsilon)
            {
                return prng.NextInt(4);
            }
            List<int> best = Greedy(cell);
            return best.Count == 1 ? best[0] : best[prng.NextInt(best.Count)];
        }

        /// <summary>The Q-learning update towards the reward plus the discounted value of the best next move.</summary>
        public void Update(int cell, int move, double reward, int after)
        {
            double future = 0.0;
            if (after != Maze.Goal)
            {
                future = Q[after, 0];
                for (int m = 1; m < 4; m++)
                {
                    future = Math.Max(future, Q[after, m]);
                }
            }
            Q[cell, move] += alpha * (reward + gamma * future - Q[cell, move]);
        }

        /// <summary>One real episode from the start, with planning after every move. Returns the number of moves.</summary>
        public int Episode(int maxSteps)
        {
            int cell = Maze.Start;
            int steps = 0;
            while (cell != Maze.Goal && steps < maxSteps)
            {
                int move = Choose(cell);
                (double reward, int after) = Maze.Step(cell, move);
                Update(cell, move, reward, after);
                if (Model[cell, move] is null)
                {
                    Seen.Add((cell, move));
                }
                Model[cell, move] = (reward, after);
                for (int i = 0; i < planning; i++)
                {
                    (int was, int made) = Seen[prng.NextInt(Seen.Count)];
                    (double imaginedReward, int imaginedAfter) = Model[was, made]!.Value;
                    Update(was, made, imaginedReward, imaginedAfter);
                }
                cell = after;
                steps++;
            }
            return steps;
        }
    }

    /// <summary>
    /// Draws one agent: its greedy move as an arrow in every cell it values, and its model as a table that gains
    /// a row for each cell the agent has moved from.
    /// </summary>
    private sealed class View
    {
        private readonly Agent _agent;
        private readonly TracedGrid _grid;
        private readonly string[] _arrows;
        private readonly int[] _rows;
        private readonly int[,] _known; // the destination each model cell shows
        private readonly TracedGrid? _table;

        public View(Tracer t, Agent agent, bool showModel)
        {
            _agent = agent;
            _grid = agent.Maze.Grid;
            _arrows = Enumerable.Repeat("", _grid.Size).ToArray();
            _rows = Enumerable.Repeat(-1, _grid.Size).ToArray();
            _known = new int[_grid.Size, 4];
            for (int cell = 0; cell < _grid.Size; cell++)
            {
                for (int move = 0; move < 4; move++)
                {
                    _known[cell, move] = -2;
                }
            }
            _table = showModel ? t.Table("model", [], Arrows) : null;
        }

        private string Name(int cell) => $"{_grid.Row(cell)},{_grid.Col(cell)}";

        public void Show()
        {
            for (int cell = 0; cell < _grid.Size; cell++)
            {
                if (cell == _agent.Maze.Goal || _grid.IsWall(_grid.Row(cell), _grid.Col(cell)))
                {
                    continue;
                }
                int best = _agent.Greedy(cell)[0];
                string arrow = _agent.Q[cell, best] > 0.0 ? Arrows[best] : "";
                if (arrow != _arrows[cell])
                {
                    _arrows[cell] = arrow;
                    if (arrow == "")
                    {
                        _grid.Clear(_grid.Row(cell), _grid.Col(cell));
                    }
                    else
                    {
                        _grid.SetText(_grid.Row(cell), _grid.Col(cell), arrow);
                    }
                }
            }
            if (_table is null)
            {
                return;
            }
            foreach ((int cell, int move) in _agent.Seen)
            {
                int after = _agent.Model[cell, move]!.Value.After;
                if (_rows[cell] == -1)
                {
                    _rows[cell] = _table.AddRow(Name(cell));
                }
                if (_known[cell, move] != after)
                {
                    if (_known[cell, move] != -2)
                    {
                        _table.Mark(_rows[cell], move, "rejected");
                    }
                    _known[cell, move] = after;
                    _table.SetText(_rows[cell], move, after == cell ? "stays" : Name(after));
                }
            }
        }
    }

    private static int CellAt(TracedGrid grid, JsonElement position) =>
        grid.Cell(position[0].GetInt32(), position[1].GetInt32());

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Goal");
        t.Legend("active", "Start");
        t.Legend("rejected", "Wall that moves / corrected by experience");
        TracedGrid grid = t.Grid("maze", input.GetProperty("maze"));
        int start = CellAt(grid, input.GetProperty("start"));
        int goal = CellAt(grid, input.GetProperty("goal"));
        List<int> closed = input.GetProperty("closed").EnumerateArray().Select(p => CellAt(grid, p)).ToList();
        var maze = new Maze(grid, start, goal, closed);
        grid.MarkCell(start, "active");
        grid.MarkCell(goal, "target");
        foreach (int cell in closed)
        {
            grid.MarkCell(cell, "rejected");
        }
        List<int> plans = input.GetProperty("planning").EnumerateArray().Select(x => x.GetInt32()).ToList();
        ulong seed = input.GetProperty("seed").GetUInt64();
        List<Agent> agents = plans.Select(n => new Agent(maze, n, input.GetProperty("alpha").GetDouble(),
            input.GetProperty("gamma").GetDouble(), input.GetProperty("epsilon").GetDouble(), new Prng(seed))).ToList();
        int shown = input.GetProperty("shown").GetInt32();
        var view = new View(t, agents[shown], plans[shown] > 0);
        List<string> names = plans.Select(n => $"n = {n}").ToList();
        TracedPlot chart = t.Plot("steps per episode", names, "episode", "moves", logY: true);
        chart.Reference("shortest", maze.Shortest());
        t.Set("planning n", plans[shown]);
        JsonElement change = input.GetProperty("change");
        int episodes = input.GetProperty("episodes").GetInt32();
        int maxSteps = input.GetProperty("max_steps").GetInt32();
        for (int episode = 1; episode <= episodes; episode++)
        {
            if (change.ValueKind != JsonValueKind.Null && episode == change.GetProperty("episode").GetInt32())
            {
                foreach (JsonElement position in change.GetProperty("close").EnumerateArray())
                {
                    maze.Closed[CellAt(grid, position)] = true;
                    grid.MarkCell(CellAt(grid, position), "rejected");
                }
                foreach (JsonElement position in change.GetProperty("open").EnumerateArray())
                {
                    maze.Closed[CellAt(grid, position)] = false;
                    grid.MarkCell(CellAt(grid, position), "idle");
                }
                chart.Reference("shortest", maze.Shortest());
                t.Note("The maze changes. The agents' models still describe the old maze until real moves correct them");
            }
            t.Set("episode", episode);
            for (int a = 0; a < agents.Count; a++)
            {
                int steps = agents[a].Episode(maxSteps);
                chart.Add(names[a], episode, steps);
            }
            view.Show();
        }
        for (int a = 0; a < agents.Count; a++)
        {
            int cell = start;
            bool[] visited = new bool[grid.Size];
            int moves = 0;
            while (cell != goal && !visited[cell])
            {
                visited[cell] = true;
                cell = maze.Step(cell, agents[a].Greedy(cell)[0]).After;
                moves++;
            }
            string result = cell == goal ? $"reach the goal in {moves} moves" : "never reach the goal";
            t.Note($"{names[a]}: following its best moves from the start, it would {result}");
        }
    }
}
