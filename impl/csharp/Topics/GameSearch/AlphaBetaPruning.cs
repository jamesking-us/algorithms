// Alpha-beta pruning: minimax that stops looking at a position once it cannot change the answer.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public sealed class AlphaBetaPruning
{
    private const int Infinity = 1_000_000; // beyond any score in a tree

    /// <summary>A position in the game: a leaf with a score, or a choice between moves.</summary>
    public sealed class Position(TracedNode view)
    {
        /// <summary>The node on screen; it holds the position's value once that is known.</summary>
        public TracedNode View { get; } = view;

        /// <summary>The positions one move away, in input order.</summary>
        public List<Position> Moves { get; } = [];

        /// <summary>The move the player whose turn it is should choose.</summary>
        public int Best { get; set; } = -1;
    }

    private readonly Tracer _t;

    public AlphaBetaPruning(Tracer t)
    {
        _t = t;
    }

    /// <summary>How many leaf scores have been looked at.</summary>
    public int Leaves { get; private set; }

    /// <summary>Draw the positions described by nested lists `depth` levels deep, under `parent` if there is one.</summary>
    public static Position Build(JsonElement tree, int depth, bool maximizing, TracedNodes nodes, Position? parent = null)
    {
        bool leaf = depth == 0;
        var position = new Position(nodes.Create(leaf ? tree.GetInt32() : 0));
        if (parent is not null)
        {
            parent.View.SetChild(parent.Moves.Count.ToString(), position.View);
            parent.Moves.Add(position);
        }
        if (!leaf)
        {
            position.View.Note(maximizing ? "max" : "min");
            foreach (JsonElement subtree in tree.EnumerateArray())
            {
                Build(subtree, depth - 1, !maximizing, nodes, position);
            }
        }
        return position;
    }

    private static int CountLeaves(Position position)
    {
        if (position.Moves.Count == 0)
        {
            return 1;
        }
        int total = 0;
        foreach (Position move in position.Moves)
        {
            total += CountLeaves(move);
        }
        return total;
    }

    /// <summary>A bound as text. The infinities stand for "no bound yet".</summary>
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

    private static string Window(int alpha, int beta) => $"α={Bound(alpha)} β={Bound(beta)}";

    /// <summary>Rule out a position and everything below it: none of it will be looked at.</summary>
    private static void Prune(Position position)
    {
        position.View.Mark("rejected");
        foreach (Position move in position.Moves)
        {
            Prune(move);
        }
    }

    /// <summary>
    /// The minimax value of a position, exact whenever it lies strictly between alpha and beta.
    /// Alpha is the score Max can already be sure of from the moves tried on the way down, and
    /// beta the score Min can be sure of. Outside that window only a bound is returned.
    /// </summary>
    public int Value(Position position, bool maximizing, int alpha, int beta)
    {
        _t.Enter("alphabeta", [("turn", maximizing ? "max" : "min"), ("alpha", Bound(alpha)), ("beta", Bound(beta))]);
        position.View.Mark("active");
        if (position.Moves.Count == 0)
        {
            int score = position.View.Value(); // the game ends here, or the look-ahead does: the score is given
            Leaves++;
            _t.Set("leaves evaluated", Leaves);
            position.View.Mark("visited");
            _t.Exit();
            return score;
        }

        int low = alpha; // the window on arrival
        int high = beta;
        position.View.Note(Window(alpha, beta));
        int value = maximizing ? -Infinity : Infinity;
        for (int k = 0; k < position.Moves.Count; k++)
        {
            int reply = Value(position.Moves[k], !maximizing, alpha, beta);
            if (maximizing ? reply > value : reply < value)
            {
                value = reply;
                position.Best = k;
                position.View.SetValue(value);
            }
            if (maximizing && value > alpha)
            {
                alpha = value;
                position.View.Note(Window(alpha, beta));
            }
            if (!maximizing && value < beta)
            {
                beta = value;
                position.View.Note(Window(alpha, beta));
            }
            if (alpha >= beta)
            {
                if (k + 1 < position.Moves.Count)
                {
                    string other = maximizing ? "Min" : "Max";
                    _t.Note($"beta {Bound(beta)} ≤ alpha {Bound(alpha)}: {other} already has a choice at least as good "
                        + "higher up and will not let play come here. The moves not yet tried are pruned");
                    for (int rest = k + 1; rest < position.Moves.Count; rest++)
                    {
                        Prune(position.Moves[rest]);
                    }
                }
                break;
            }
        }

        // Inside the window the value is exact; at or beyond an edge it is only a bound.
        if (value <= low)
        {
            position.View.Note($"≤{value}");
        }
        else if (value >= high)
        {
            position.View.Note($"≥{value}");
        }
        else
        {
            position.View.Note("");
        }
        position.View.Mark("visited");
        _t.Exit();
        return value;
    }

    /// <summary>The moves both players choose from the root on, marked as the answer.</summary>
    public static List<int> BestLine(Position root)
    {
        var line = new List<int>();
        Position position = root;
        position.View.Mark("path");
        while (position.Moves.Count > 0)
        {
            line.Add(position.Best);
            position = position.Moves[position.Best];
            position.View.Mark("path");
        }
        return line;
    }

    /// <summary>
    /// Evaluate a game tree with Max to move at the root. Returns its value, the best line of play
    /// and the number of leaves that had to be looked at.
    /// </summary>
    public static (int Value, List<int> Line, int Leaves) Solve(JsonElement tree, int depth, Tracer t)
    {
        TracedNodes nodes = t.Nodes("tree", "tree");
        Position root = Build(tree, depth, true, nodes);
        var search = new AlphaBetaPruning(t);
        int value = search.Value(root, true, -Infinity, Infinity);
        List<int> line = BestLine(root);
        int total = CountLeaves(root);
        t.Note($"Max should play move {line[0] + 1} for a score of {value}. Alpha-beta looked at {search.Leaves} "
            + $"of the {total} leaves; minimax looks at all {total} and gives the same answer");
        return (value, line, search.Leaves);
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("tree"), input.GetProperty("depth").GetInt32(), t);
}
