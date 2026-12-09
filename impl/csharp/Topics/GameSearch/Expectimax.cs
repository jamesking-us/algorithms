// Expectimax: the value of a game tree in which some moves are made by chance, not by an opponent.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public sealed class Expectimax
{
    private const double Infinity = 1_000_000.0; // beyond any score in a tree

    /// <summary>
    /// The positions of a game tree, numbered in the order they are drawn: each parent before its children.
    /// `levels` says who moves at each depth: "max", "min" or "chance". Below the last level are the
    /// leaves, which hold the scores the game can end with.
    /// </summary>
    public sealed class GameTree
    {
        /// <summary>Who moves at each position; "leaf" where the game ends.</summary>
        public List<string> Kind { get; } = [];

        /// <summary>The score at each leaf (0 elsewhere).</summary>
        public List<int> Score { get; } = [];

        /// <summary>The positions one move away, in input order.</summary>
        public List<List<int>> Moves { get; } = [];

        private readonly List<string> _levels;
        private readonly List<double> _x = []; // where each position is drawn
        private readonly List<double> _y = [];
        private int _leaves;

        public GameTree(JsonElement tree, List<string> levels)
        {
            _levels = levels;
            Add(tree, 0);
        }

        private int Add(JsonElement tree, int depth)
        {
            int position = Kind.Count;
            int last = _levels.Count;
            Kind.Add(depth == last ? "leaf" : _levels[depth]);
            Score.Add(depth == last ? tree.GetInt32() : 0);
            Moves.Add([]);
            _x.Add(0.0);
            _y.Add(0.08 + 0.84 * depth / last);
            if (depth == last)
            {
                _x[position] = _leaves; // leaves side by side; rescaled once all are counted
                _leaves++;
                return position;
            }
            foreach (JsonElement subtree in tree.EnumerateArray())
            {
                int move = Add(subtree, depth + 1);
                Moves[position].Add(move);
            }
            // A parent sits midway over its first and last child.
            _x[position] = (_x[Moves[position][0]] + _x[Moves[position][^1]]) / 2.0;
            return position;
        }

        /// <summary>The tree in the standard graph shape. Leaves are labelled with their scores, the others with who moves.</summary>
        public JsonElement Drawing()
        {
            var nodes = new List<object>();
            var edges = new List<int[]>();
            for (int position = 0; position < Kind.Count; position++)
            {
                double x = 0.05 + 0.9 * (_x[position] + 0.5) / _leaves;
                string label = Kind[position] == "leaf" ? Score[position].ToString() : Kind[position];
                nodes.Add(new { label, x, y = _y[position] });
                foreach (int move in Moves[position])
                {
                    edges.Add([position, move]);
                }
            }
            return JsonSerializer.SerializeToElement(new { directed = true, nodes, edges });
        }
    }

    /// <summary>A value rounded to two decimals, without trailing zeros: 5.5, 4.33, 6.</summary>
    public static string Shown(double value)
    {
        int hundredths = value < 0 ? (int)(-value * 100.0 + 0.5) : (int)(value * 100.0 + 0.5);
        string sign = value < 0 && hundredths > 0 ? "-" : "";
        int whole = hundredths / 100;
        int rest = hundredths % 100;
        if (rest == 0)
        {
            return $"{sign}{whole}";
        }
        if (rest % 10 == 0)
        {
            return $"{sign}{whole}.{rest / 10}";
        }
        return $"{sign}{whole}.{rest / 10}{rest % 10}";
    }

    private readonly GameTree _game;
    private readonly TracedGraph _graph;
    private readonly TracedGrid _table; // the value of each move at the root, filled in as it is found

    /// <summary>The move chosen at each max or min position.</summary>
    public int[] Best { get; }

    public Expectimax(GameTree game, TracedGraph graph, TracedGrid table)
    {
        _game = game;
        _graph = graph;
        _table = table;
        Best = Enumerable.Repeat(-1, game.Kind.Count).ToArray();
    }

    /// <summary>The score expected from here when Max and Min choose their best moves and chance moves are fair dice.</summary>
    public double Value(int position)
    {
        _graph.MarkNode(position, "active");
        string kind = _game.Kind[position];
        double value;
        if (kind == "leaf")
        {
            value = _game.Score[position];
        }
        else if (kind == "chance")
        {
            double total = 0.0;
            foreach (int outcome in _graph.Neighbors(position))
            {
                total += Value(outcome);
            }
            // Every outcome is equally likely, so the expected score is the average.
            value = total / _game.Moves[position].Count;
        }
        else
        {
            value = kind == "max" ? -Infinity : Infinity;
            int k = 0;
            foreach (int move in _graph.Neighbors(position))
            {
                double reply = Value(move);
                if (position == 0)
                {
                    _table.SetReal(k, 0, reply);
                }
                if (kind == "max" ? reply > value : reply < value)
                {
                    value = reply;
                    Best[position] = k;
                }
                k++;
            }
        }
        if (kind != "leaf")
        {
            _graph.SetValue(position, value);
        }
        _graph.MarkNode(position, "visited");
        return value;
    }

    /// <summary>Minimax on the same tree: every chance move is assumed to go as badly for Max as it can.</summary>
    public static double WorstCase(GameTree game, int position)
    {
        string kind = game.Kind[position];
        if (kind == "leaf")
        {
            return game.Score[position];
        }
        double value = kind != "max" ? Infinity : -Infinity;
        foreach (int move in game.Moves[position])
        {
            double reply = WorstCase(game, move);
            if (kind == "max" ? reply > value : reply < value)
            {
                value = reply;
            }
        }
        return value;
    }

    private static string ChanceLabel(int outcomes) => $"1/{outcomes}";

    /// <summary>
    /// Evaluate the tree with Max to move at the root, by expectimax and, for comparison, by minimax.
    /// Returns the expectimax value and move, then the minimax value and move.
    /// </summary>
    public static (double Expected, int Choice, double Sure, int Cautious) Solve(JsonElement tree, List<string> levels, Tracer t)
    {
        var game = new GameTree(tree, levels);
        TracedGraph graph = t.Graph("tree", game.Drawing());
        for (int position = 0; position < game.Kind.Count; position++)
        {
            if (game.Kind[position] == "chance")
            {
                foreach (int outcome in game.Moves[position])
                {
                    graph.LabelEdge(position, outcome, ChanceLabel(game.Moves[position].Count));
                }
            }
        }
        List<int> rootMoves = game.Moves[0];
        TracedGrid table = t.Table("root moves", rootMoves.Select((_, k) => $"move {k + 1}").ToList(), ["expectimax", "minimax"]);

        var search = new Expectimax(game, graph, table);
        double expected = search.Value(0);
        int choice = search.Best[0];

        // The same tree under minimax: the chance outcomes are treated as an opponent's choices.
        int cautious = 0;
        double sure = -Infinity;
        for (int k = 0; k < rootMoves.Count; k++)
        {
            double guaranteed = WorstCase(game, rootMoves[k]);
            table.SetReal(k, 1, guaranteed);
            if (guaranteed > sure)
            {
                sure = guaranteed;
                cautious = k;
            }
        }

        table.Mark(choice, 0, "path");
        table.Mark(cautious, 1, "path");
        graph.MarkNode(0, "path");
        graph.MarkEdge(0, rootMoves[choice], "path");
        graph.MarkNode(rootMoves[choice], "path");
        if (choice == cautious)
        {
            t.Note($"Both agree on move {choice + 1}: it has the best average, {Shown(expected)}, "
                + $"and the best guaranteed score, {Shown(sure)}");
        }
        else
        {
            t.Note($"Expectimax plays move {choice + 1} for an average of {Shown(expected)}. Minimax, which "
                + $"expects the worst from every roll, would play move {cautious + 1} for a sure {Shown(sure)}");
        }
        return (expected, choice, sure, cautious);
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("tree"),
            input.GetProperty("levels").EnumerateArray().Select(level => level.GetString()!).ToList(), t);
}
