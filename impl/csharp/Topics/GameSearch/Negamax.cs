// Negamax with iterative deepening: alpha-beta search written once for both players, run deeper and deeper.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public sealed class Negamax
{
    private const int Infinity = 1_000_000; // beyond any score in a tree

    /// <summary>
    /// A position in the game. `Score` is from Max's point of view: the final score where the game
    /// ends, and elsewhere an estimate, used when the search has to stop there.
    /// </summary>
    public sealed class Position(TracedNode view, int score, bool maxToMove)
    {
        /// <summary>The node on screen; it holds the position's value for the player to move.</summary>
        public TracedNode View { get; } = view;

        public int Score { get; } = score;

        public bool MaxToMove { get; } = maxToMove;

        /// <summary>The positions one move away, in input order.</summary>
        public List<Position> Moves { get; } = [];

        /// <summary>The order in which to try the moves: the best of the last pass first.</summary>
        public List<int> Order { get; set; } = [];

        /// <summary>The move found best by the last search of this position.</summary>
        public int Best { get; set; } = -1;

        /// <summary>Whether the last pass changed the node on screen.</summary>
        public bool Touched { get; set; }
    }

    private readonly Tracer _t;

    /// <summary>Positions looked at, over all passes.</summary>
    public int Searched { get; private set; }

    public Negamax(Tracer t)
    {
        _t = t;
    }

    /// <summary>Draw a position and everything below it. A node shows its value once searched, and 0 until then.</summary>
    public static Position Build(JsonElement spec, bool maxToMove, TracedNodes nodes, Position? parent = null)
    {
        JsonElement moves = spec.GetProperty("moves");
        bool leaf = moves.GetArrayLength() == 0;
        int score = spec.GetProperty("score").GetInt32();
        var position = new Position(nodes.Create(leaf ? score : 0), score, maxToMove);
        if (parent is not null)
        {
            parent.View.SetChild(parent.Moves.Count.ToString(), position.View);
            parent.Moves.Add(position);
        }
        position.View.Note(maxToMove ? "Max" : "Min");
        int k = 0;
        foreach (JsonElement move in moves.EnumerateArray())
        {
            Build(move, !maxToMove, nodes, position);
            position.Order.Add(k);
            k++;
        }
        return position;
    }

    private static string Bound(int value)
    {
        if (value >= Infinity)
        {
            return "+∞";
        }
        if (value <= -Infinity)
        {
            return "-∞";
        }
        return value.ToString();
    }

    /// <summary>
    /// The value of a position for the player to move, looking `depth` moves ahead.
    /// Both players maximise their own value, and one player's gain is the other's loss, so a
    /// move is worth to the mover the negative of what the position after it is worth to the
    /// opponent. As in alpha-beta, the result is exact when it lies strictly between alpha and beta.
    /// </summary>
    public int Value(Position position, int depth, int alpha, int beta)
    {
        _t.Enter("negamax", [("depth", depth), ("alpha", Bound(alpha)), ("beta", Bound(beta))]);
        position.View.Mark("active");
        position.Touched = true;
        Searched++;
        int sign = position.MaxToMove ? 1 : -1;
        int value;
        if (position.Moves.Count == 0 || depth == 0)
        {
            value = sign * position.Score; // the game is over, or the look-ahead is: use the score or the estimate
            position.View.SetValue(value);
            position.View.Mark(position.Moves.Count == 0 ? "visited" : "frontier");
            _t.Exit();
            return value;
        }

        value = -Infinity;
        for (int tried = 0; tried < position.Order.Count; tried++)
        {
            int k = position.Order[tried];
            int reply = -Value(position.Moves[k], depth - 1, -beta, -alpha);
            if (reply > value)
            {
                value = reply;
                position.Best = k;
                position.View.SetValue(value);
            }
            alpha = Math.Max(alpha, value);
            if (alpha >= beta)
            {
                if (tried + 1 < position.Order.Count)
                {
                    _t.Note($"{Bound(value)} ≥ beta {Bound(beta)}: the opponent will not allow this. The other moves are pruned");
                    for (int rest = tried + 1; rest < position.Order.Count; rest++)
                    {
                        Prune(position.Moves[position.Order[rest]]);
                    }
                }
                break;
            }
        }
        // Next time, try the best move first and the others in the order they had.
        int best = position.Best;
        position.Order = [best, .. position.Order.Where(k => k != best)];
        position.View.Mark("visited");
        _t.Exit();
        return value;
    }

    /// <summary>Rule out a position and everything below it in this pass.</summary>
    private static void Prune(Position position)
    {
        position.View.Mark("rejected");
        position.Touched = true;
        foreach (Position move in position.Moves)
        {
            Prune(move);
        }
    }

    /// <summary>Clear what the last pass left on screen.</summary>
    private static void Reset(Position position)
    {
        if (position.Touched)
        {
            position.View.Mark("idle");
            if (position.Moves.Count > 0)
            {
                position.View.SetValue(0);
            }
            else
            {
                position.View.SetValue(position.Score);
            }
            position.Touched = false;
        }
        foreach (Position move in position.Moves)
        {
            Reset(move);
        }
    }

    /// <summary>Forget what earlier passes learned about the order of moves.</summary>
    private static void Unordered(Position position)
    {
        position.Order = Enumerable.Range(0, position.Moves.Count).ToList();
        foreach (Position move in position.Moves)
        {
            Unordered(move);
        }
    }

    /// <summary>The moves both players choose from the root on, as far as the last pass looked, marked as the answer.</summary>
    public static List<int> BestLine(Position root, int depth)
    {
        var line = new List<int>();
        Position position = root;
        position.View.Mark("path");
        while (position.Moves.Count > 0 && line.Count < depth)
        {
            line.Add(position.Best);
            position = position.Moves[position.Best];
            position.View.Mark("path");
        }
        return line;
    }

    /// <summary>
    /// Search to depth 1, then 2, and so on to `maxDepth`. Each pass tries first the moves the last one found best.
    /// Returns the value of the root for Max and the number of positions the last pass looked at.
    /// </summary>
    private static (int Value, int Cost) IterativeDeepening(Position root, int maxDepth, TracedGrid passes, Tracer t)
    {
        var search = new Negamax(t);
        int value = 0;
        int cost = 0;
        for (int depth = 1; depth <= maxDepth; depth++)
        {
            if (depth > 1)
            {
                Reset(root);
                t.Note("Search again, one move deeper. Every position tries the best move of the last pass first");
            }
            t.Set("depth limit", depth);
            int before = search.Searched;
            value = search.Value(root, depth, -Infinity, Infinity);
            cost = search.Searched - before;
            passes.Set(depth - 1, 0, value);
            passes.Set(depth - 1, 1, root.Best + 1);
            passes.Set(depth - 1, 2, cost);
        }
        return (value, cost);
    }

    /// <summary>
    /// Search a game tree with Max to move at the root. Returns the value, the best line of play, and the
    /// number of positions the deepest pass looked at with move ordering from the earlier passes and without it.
    /// </summary>
    public static (int Value, List<int> Line, int Cost, int Plain) Solve(JsonElement tree, int maxDepth, Tracer t)
    {
        TracedNodes nodes = t.Nodes("tree", "tree");
        Position root = Build(tree, true, nodes);
        TracedGrid passes = t.Table("passes", Enumerable.Range(1, maxDepth).Select(d => $"depth {d}").ToList(),
            ["value", "move", "positions"]);
        (int value, int cost) = IterativeDeepening(root, maxDepth, passes, t);
        List<int> line = BestLine(root, maxDepth);

        // The deepest pass once more, with every move list in input order, not recorded: what the ordering saved.
        t.Pause();
        Unordered(root);
        var plain = new Negamax(t);
        plain.Value(root, maxDepth, -Infinity, Infinity);
        t.Resume();
        t.Note($"Max plays move {line[0] + 1} for {value}");
        if (cost <= plain.Searched)
        {
            t.Note($"With the best moves of the earlier passes first, the depth {maxDepth} pass looked at {cost} "
                + $"positions; with the moves in input order it would have looked at {plain.Searched}");
        }
        else
        {
            t.Note($"The depth {maxDepth} pass looked at {cost} positions, more than the {plain.Searched} it would "
                + "have needed with the moves in input order: the shallower passes put a bad move first");
        }
        return (value, line, cost, plain.Searched);
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("tree"), input.GetProperty("depth").GetInt32(), t);
}
