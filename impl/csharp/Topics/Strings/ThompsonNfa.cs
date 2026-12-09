// Regular expressions by Thompson's construction: compile the expression to an NFA, then follow every path at once.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

/// <summary>
/// The machine. States are numbered from 0 in the order they are made.
/// A character state reads its character and moves on along <c>out</c>. A split state reads
/// nothing and moves on along both <c>out</c> and <c>out1</c>. The accepting state has no arrow.
/// </summary>
public sealed class ThompsonNfa
{
    private enum Kind { Char, Cat, Alt, Star, Plus, Opt }

    /// <summary>A node of the expression's syntax tree.</summary>
    private sealed class Tree
    {
        public readonly Kind Kind;
        public readonly int At; // where its character or operator stands in the expression; -1 for Cat
        public readonly Tree? Left;
        public readonly Tree? Right;
        public int State = -1; // the state made for it; Cat makes none
        public readonly int Width; // the room its states take in the drawing: columns,
        public readonly int Height; // and half rows

        public Tree(Kind kind, int at, Tree? left = null, Tree? right = null)
        {
            (Kind, At, Left, Right) = (kind, at, left, right);
            if (kind == Kind.Char)
            {
                (Width, Height) = (1, 2);
            }
            else if (kind == Kind.Cat) // side by side
            {
                (Width, Height) = (left!.Width + right!.Width, Math.Max(left.Height, right.Height));
            }
            else if (kind == Kind.Alt) // the split state, then one side above the other
            {
                (Width, Height) = (1 + Math.Max(left!.Width, right!.Width), left.Height + right.Height);
            }
            else // a repetition: the split state under the body
            {
                (Width, Height) = (left!.Width, left.Height + 2);
            }
        }
    }

    /// <summary>
    /// Reads an expression made of characters, <c>|</c>, <c>*</c>, <c>+</c>, <c>?</c> and parentheses.
    /// alternation = sequence { "|" sequence };  sequence = repeat { repeat };
    /// repeat = atom { "*" | "+" | "?" };  atom = character | "(" alternation ")".
    /// The expression is taken to be well formed.
    /// </summary>
    private sealed class Parser(string source)
    {
        private int _pos;

        /// <summary>The next character, or '\0' at the end.</summary>
        private char Peek() => _pos < source.Length ? source[_pos] : '\0';

        public Tree Alternation()
        {
            Tree tree = Sequence();
            while (Peek() == '|')
            {
                int at = _pos;
                _pos++;
                Tree right = Sequence();
                tree = new Tree(Kind.Alt, at, tree, right);
            }
            return tree;
        }

        private Tree Sequence()
        {
            Tree tree = Repeat();
            while (Peek() != '\0' && Peek() != '|' && Peek() != ')')
            {
                Tree right = Repeat();
                tree = new Tree(Kind.Cat, -1, tree, right);
            }
            return tree;
        }

        private Tree Repeat()
        {
            Tree tree = Atom();
            while (Peek() is '*' or '+' or '?')
            {
                Kind kind = Peek() switch { '*' => Kind.Star, '+' => Kind.Plus, _ => Kind.Opt };
                tree = new Tree(kind, _pos, tree);
                _pos++;
            }
            return tree;
        }

        private Tree Atom()
        {
            if (Peek() == '(')
            {
                _pos++;
                Tree inner = Alternation();
                _pos++; // the closing parenthesis
                return inner;
            }
            var tree = new Tree(Kind.Char, _pos);
            _pos++;
            return tree;
        }
    }

    /// <summary>
    /// A piece of the machine under construction: where it starts, and its arrows that lead nowhere yet.
    /// The exit (state, 0) is the state's arrow <c>out</c>; (state, 1) is <c>out1</c>.
    /// </summary>
    private sealed record Fragment(int Start, List<(int State, int Which)> Exits);

    private readonly TracedText _regex;
    private readonly TracedGraph _graph;
    private readonly List<string> _label = []; // what a state shows: its character, its operator, or "ok"
    private readonly List<char> _reads = []; // the character a state reads, or '\0' if it reads nothing
    private readonly List<int> _out = [];
    private readonly List<int> _out1 = [];
    private readonly List<int> _column = []; // where the state is drawn
    private readonly List<int> _row = [];
    private readonly int[] _seen; // the last step at which each state was reached
    private readonly int _start;
    private readonly int _accept;

    public ThompsonNfa(TracedText regex, Tracer t)
    {
        _regex = regex;
        string source = regex.ToString();
        Tree tree = new Parser(source).Alternation();
        Fragment whole = Build(tree, source);
        _accept = AddState("ok", '\0', -1);
        Patch(whole.Exits, _accept);
        _start = whole.Start;

        Place(tree, 0, 0);
        _column[_accept] = tree.Width;
        _row[_accept] = tree.Height / 2;
        _graph = t.Graph("nfa", Drawing(tree.Width, tree.Height));
        t.Note("A letter state reads its letter and moves on; an operator state moves on without reading");
        _seen = new int[_label.Count];
        Array.Fill(_seen, -1);
    }

    private int AddState(string label, char reads, int at)
    {
        _label.Add(label);
        _reads.Add(reads);
        _out.Add(-1);
        _out1.Add(-1);
        _column.Add(0);
        _row.Add(0);
        if (at >= 0)
        {
            _regex.Mark(at, "done");
        }
        return _label.Count - 1;
    }

    /// <summary>Point every loose arrow at the target.</summary>
    private void Patch(List<(int State, int Which)> exits, int target)
    {
        foreach (var (state, which) in exits)
        {
            if (which == 0)
            {
                _out[state] = target;
            }
            else
            {
                _out1[state] = target;
            }
        }
    }

    /// <summary>Thompson's construction: one case for each kind of node, working upwards from the characters.</summary>
    private Fragment Build(Tree tree, string source)
    {
        if (tree.Kind == Kind.Char)
        {
            int made = AddState(source[tree.At].ToString(), source[tree.At], tree.At);
            tree.State = made;
            return new Fragment(made, [(made, 0)]);
        }
        Fragment left = Build(tree.Left!, source);
        if (tree.Kind == Kind.Cat) // left, then right
        {
            Fragment right = Build(tree.Right!, source);
            Patch(left.Exits, right.Start);
            return new Fragment(left.Start, right.Exits);
        }
        if (tree.Kind == Kind.Alt) // a split state chooses left or right
        {
            Fragment right = Build(tree.Right!, source);
            int split = AddState("|", '\0', tree.At);
            tree.State = split;
            _out[split] = left.Start;
            _out1[split] = right.Start;
            return new Fragment(split, [.. left.Exits, .. right.Exits]);
        }
        // The three repetitions: a split state either enters the body or leaves.
        int state = AddState(source[tree.At].ToString(), '\0', tree.At);
        tree.State = state;
        _out[state] = left.Start;
        if (tree.Kind == Kind.Opt) // the body once, or not at all
        {
            return new Fragment(state, [.. left.Exits, (state, 1)]);
        }
        Patch(left.Exits, state); // after the body, back to the choice
        if (tree.Kind == Kind.Star) // the choice comes first: the body may be skipped
        {
            return new Fragment(state, [(state, 1)]);
        }
        return new Fragment(left.Start, [(state, 1)]); // plus: the body comes first
    }

    /// <summary>
    /// Lay the states out left to right in the order the text meets them, in a box whose corner is given.
    /// The two sides of an alternation go above one another, and the split state of a
    /// repetition goes under the body it repeats.
    /// </summary>
    private void Place(Tree tree, int column, int row)
    {
        if (tree.Kind == Kind.Char)
        {
            (_column[tree.State], _row[tree.State]) = (column, row + 1);
        }
        else if (tree.Kind == Kind.Cat)
        {
            Place(tree.Left!, column, row + (tree.Height - tree.Left!.Height) / 2);
            Place(tree.Right!, column + tree.Left.Width, row + (tree.Height - tree.Right!.Height) / 2);
        }
        else if (tree.Kind == Kind.Alt)
        {
            (_column[tree.State], _row[tree.State]) = (column, row + tree.Height / 2);
            Place(tree.Left!, column + 1, row);
            Place(tree.Right!, column + 1, row + tree.Left!.Height);
        }
        else
        {
            Place(tree.Left!, column, row);
            int under = tree.Kind == Kind.Plus ? column + tree.Width - 1 : column;
            (_column[tree.State], _row[tree.State]) = (under, row + tree.Left!.Height + 1);
        }
    }

    /// <summary>The machine in the standard graph shape. A node's label is what the state reads, or its operator.</summary>
    private JsonElement Drawing(int columns, int rows)
    {
        var nodes = new List<object>();
        var edges = new List<int[]>();
        for (int s = 0; s < _label.Count; s++)
        {
            double x = 0.04 + 0.92 * _column[s] / columns;
            double y = 0.5 + 0.4 * (2 * _row[s] - rows) / Math.Max(1, rows - 2);
            nodes.Add(new { label = _label[s], x, y });
            if (_out[s] >= 0) edges.Add([s, _out[s]]);
            if (_out1[s] >= 0) edges.Add([s, _out1[s]]);
        }
        return JsonSerializer.SerializeToElement(new { directed = true, nodes, edges });
    }

    /// <summary>Add a state to the set being gathered. A split state is passed through at once, along both arrows.</summary>
    private void Reach(int state, int step, List<int> reached)
    {
        if (_seen[state] == step) return;
        _seen[state] = step;
        if (_out1[state] >= 0) // only split states have a second arrow
        {
            _graph.Inspect(state, _out[state]);
            Reach(_out[state], step, reached);
            _graph.Inspect(state, _out1[state]);
            Reach(_out1[state], step, reached);
            return;
        }
        reached.Add(state);
        _graph.MarkNode(state, "frontier");
    }

    /// <summary>Does the expression match the whole text? Keeps the set of states the machine could be in.</summary>
    public bool Matches(TracedText text, Tracer t)
    {
        var current = new List<int>();
        Reach(_start, 0, current);
        foreach (int state in current)
        {
            _graph.MarkNode(state, "active");
        }
        t.Set("active", current.Count);
        for (int i = 0; i < text.Length; i++)
        {
            text.Pointer("i", i);
            char letter = text.Get(i);
            var reached = new List<int>();
            foreach (int state in current)
            {
                if (_reads[state] == letter)
                {
                    _graph.Inspect(state, _out[state]);
                    Reach(_out[state], i + 1, reached);
                }
            }
            foreach (int state in current)
            {
                if (_seen[state] != i + 1)
                {
                    _graph.MarkNode(state, "idle");
                }
            }
            foreach (int state in reached)
            {
                _graph.MarkNode(state, "active");
            }
            current = reached;
            t.Set("active", current.Count);
            if (current.Count == 0)
            {
                t.Note("No state is left: no text that begins like this can match");
                return false;
            }
        }
        if (current.Contains(_accept))
        {
            _graph.MarkNode(_accept, "done");
            t.Note("The text has been read and ok is among the states: it matches");
            return true;
        }
        t.Note("The text has been read and ok is not among the states: no match");
        return false;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText regex = t.Text("regex", input.GetProperty("regex").GetString()!);
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        text.Align(regex, 0); // one picture: the text under the expression
        var nfa = new ThompsonNfa(regex, t);
        nfa.Matches(text, t);
    }
}
