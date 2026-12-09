// Minimax: the value of a game tree when one player maximises the score and the other minimises it.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public sealed class Minimax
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
    private int _leaves; // how many leaf scores have been looked at

    public Minimax(Tracer t)
    {
        _t = t;
    }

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

    /// <summary>The score the game ends with from here if both players always choose their best move.</summary>
    public int Value(Position position, bool maximizing)
    {
        _t.Enter("minimax", [("turn", maximizing ? "max" : "min")]);
        position.View.Mark("active");
        int value;
        if (position.Moves.Count == 0)
        {
            value = position.View.Value(); // the game ends here, or the look-ahead does: the score is given
            _leaves++;
            _t.Set("leaves evaluated", _leaves);
        }
        else
        {
            value = maximizing ? -Infinity : Infinity;
            for (int k = 0; k < position.Moves.Count; k++)
            {
                int reply = Value(position.Moves[k], !maximizing);
                if (maximizing ? reply > value : reply < value)
                {
                    value = reply;
                    position.Best = k;
                }
            }
            position.View.SetValue(value);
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

    /// <summary>Evaluate a game tree with Max to move at the root. Returns its value and the best line of play.</summary>
    public static (int Value, List<int> Line) Solve(JsonElement tree, int depth, Tracer t)
    {
        TracedNodes nodes = t.Nodes("tree", "tree");
        Position root = Build(tree, depth, true, nodes);
        int value = new Minimax(t).Value(root, true);
        List<int> line = BestLine(root);
        t.Note($"Max should play move {line[0] + 1}: with best play on both sides the game ends at {value}");
        return (value, line);
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("tree"), input.GetProperty("depth").GetInt32(), t);
}
