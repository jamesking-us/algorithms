// Monte Carlo tree search: choose a move by growing a tree of the moves tried so far, guided by random games.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>Search for the best first move in Nim: take 1 to maxTake stones, whoever takes the last one wins.</summary>
public sealed class MonteCarloTreeSearch
{
    private static readonly string[] Players = ["A", "B"]; // A moves first

    /// <summary>A node of the search tree: a pile of stones, and how the games played through it went.</summary>
    public sealed class Position(TracedNode view, int stones, int mover, Position? parent)
    {
        public TracedNode View { get; } = view;

        public int Stones { get; } = stones;

        /// <summary>Who made the move that led here: 0 for A, 1 for B.</summary>
        public int Mover { get; } = mover;

        public Position? Parent { get; } = parent;

        /// <summary>Children[k] is the position after taking k + 1 stones.</summary>
        public List<Position> Children { get; } = [];

        /// <summary>The games that passed through this position.</summary>
        public int Visits { get; set; }

        /// <summary>Those of them that the mover won.</summary>
        public int Wins { get; set; }
    }

    private readonly int _maxTake;
    private readonly double _exploration;
    private readonly Prng _prng;
    private readonly Tracer _t;
    private readonly TracedNodes _tree;

    public Position Root { get; }

    public MonteCarloTreeSearch(int stones, int maxTake, double exploration, Prng prng, Tracer t)
    {
        _maxTake = maxTake;
        _exploration = exploration;
        _prng = prng;
        _t = t;
        _tree = t.Nodes("tree", "tree");
        Root = new Position(_tree.Create(stones), stones, 1, null); // as if B had just moved: A is to move
        Root.View.Note("0/0");
    }

    /// <summary>Newton's method for a fixed number of steps: only + - * and /, so every language gets the same digits.</summary>
    private static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double root = x > 1.0 ? x : 1.0;
        for (int step = 0; step < 24; step++)
        {
            root = 0.5 * (root + x / root);
        }
        return root;
    }

    /// <summary>UCB1: how well the move has done so far, plus a bonus that is large while it has been tried little.</summary>
    private double Score(Position child)
    {
        double won = (double)child.Wins / child.Visits;
        double bonus = SquareRoot(Fmath.Log(child.Parent!.Visits) / child.Visits);
        return won + _exploration * bonus;
    }

    /// <summary>Walk down from the root by the best score until a position that still has a move to try, or the end.</summary>
    private Position Select()
    {
        Position position = Root;
        int stones = position.View.Value();
        while (stones > 0 && position.Children.Count == Math.Min(_maxTake, stones))
        {
            int moves = position.Children.Count;
            Position best = position.Children[0];
            double bestScore = 0.0;
            for (int take = 1; take <= moves; take++)
            {
                Position child = position.Children[take - 1];
                double score = Score(child);
                _t.Set($"score of taking {take}", score);
                if (take == 1 || score > bestScore)
                {
                    best = child;
                    bestScore = score;
                }
            }
            position = best;
            stones = position.View.Value();
            for (int take = 1; take <= moves; take++)
            {
                _t.Set($"score of taking {take}", null);
            }
        }
        return position;
    }

    /// <summary>Add the position after the first move not tried yet.</summary>
    private Position Expand(Position position)
    {
        int take = position.Children.Count + 1;
        int stones = position.Stones - take;
        var child = new Position(_tree.Create(stones), stones, 1 - position.Mover, position);
        position.Children.Add(child);
        position.View.SetChild(take.ToString(), child.View);
        return child;
    }

    /// <summary>Finish the game from a position with random moves. Returns the winner: 0 for A, 1 for B.</summary>
    private int Playout(Position position)
    {
        int stones = position.Stones;
        int player = position.Mover;
        if (stones == 0)
        {
            _t.Note($"The game is over here: {Players[player]} took the last stone and wins");
            return player;
        }
        string story = $"A random game from here ({stones} left):";
        while (stones > 0)
        {
            player = 1 - player;
            int take = 1 + _prng.NextInt(Math.Min(_maxTake, stones));
            stones -= take;
            story += $" {Players[player]} takes {take}";
            story += stones > 0 ? "," : " and wins";
        }
        _t.Note(story);
        return player;
    }

    /// <summary>Count the game in every position from the new one back up to the root.</summary>
    private static void BackUp(Position? position, int winner)
    {
        while (position != null)
        {
            position.Visits++;
            if (position.Mover == winner)
            {
                position.Wins++;
            }
            position.View.Note($"{position.Wins}/{position.Visits}");
            position = position.Parent;
        }
    }

    /// <summary>
    /// Run the four steps the given number of times. Returns how many stones the most visited first move takes.
    /// The first `shown` iterations are recorded in full. After that the walk down the tree and
    /// the random game are not recorded, only the new node and the counts that change.
    /// </summary>
    public int Search(int iterations, int shown)
    {
        for (int iteration = 1; iteration <= iterations; iteration++)
        {
            _t.Set("iteration", iteration);
            if (iteration > shown)
            {
                _t.Pause();
            }
            Position leaf = Select();
            _t.Resume(); // a node must never be added unseen
            if (leaf.Stones > 0)
            {
                leaf = Expand(leaf);
            }
            if (iteration > shown)
            {
                _t.Pause();
            }
            int winner = Playout(leaf);
            _t.Resume();
            BackUp(leaf, winner);
            if (iteration == shown && iteration < iterations)
            {
                _t.Note("Later iterations repeat these four steps. "
                    + "From here on only the new node and the counts that change are shown");
            }
        }

        Position best = Root.Children[0];
        foreach (Position child in Root.Children)
        {
            if (child.Visits > best.Visits)
            {
                best = child;
            }
        }
        int take = Root.Stones - best.Stones;
        Root.View.Mark("path");
        best.View.Mark("path");
        _t.Note($"The search chooses to take {take}: {best.Visits} of the {iterations} games "
            + $"started with that move, and A won {best.Wins} of them");
        return take;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var search = new MonteCarloTreeSearch(input.GetProperty("stones").GetInt32(),
            input.GetProperty("max_take").GetInt32(), input.GetProperty("exploration").GetDouble(),
            new Prng(input.GetProperty("seed").GetUInt64()), t);
        search.Search(input.GetProperty("iterations").GetInt32(), input.GetProperty("shown").GetInt32());
    }
}
