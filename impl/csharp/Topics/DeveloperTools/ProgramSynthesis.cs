// Program synthesis by example: find an expression that maps every example input to its wanted output
// by enumerating expressions from the smallest up. Each new expression is built from two already kept
// and is judged by its outputs on the examples; one that behaves like an expression already kept is
// dropped, so that only one representative of each behaviour is ever built upon.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public sealed class ProgramSynthesis
{
    /// <summary>An input, a constant, or an operator applied to two smaller expressions of the bank.</summary>
    public sealed class Expression
    {
        public string Text = "";
        public int Size = 1; // the number of inputs, constants and operators in it
        public int[] Values = []; // its output on each example: its behaviour
        public string Op = "";
        public int Left = -1; // positions in the bank
        public int Right = -1;
        public int Argument = -1; // which input it is, if it is one
        public int Constant;
        public int Row = -1; // its row in the table, if it is shown
    }

    public sealed record Example(int[] Args, int Want);

    private readonly Tracer _t;
    private readonly string[] _names;
    private readonly int[] _constants;
    private readonly string[] _operators;
    private readonly int[] _wanted;
    private readonly bool _prune;
    private readonly int _detailSize;
    private readonly int _maxCandidates;
    private bool _capped;
    private List<int>[] _sized = []; // _sized[s] lists the bank positions of the expressions of size s
    private int _tried;
    private readonly TracedGrid _sizes;

    public Example[] Examples { get; }
    public List<Expression> Bank { get; } = [];
    public TracedGrid Table { get; }

    public ProgramSynthesis(JsonElement input, Tracer t)
    {
        _t = t;
        _names = [.. input.GetProperty("inputs").EnumerateArray().Select(name => name.GetString()!)];
        _constants = [.. input.GetProperty("constants").EnumerateArray().Select(constant => constant.GetInt32())];
        _operators = [.. input.GetProperty("operators").EnumerateArray().Select(op => op.GetString()!)];
        Examples = ExamplesOf(input.GetProperty("examples"));
        _wanted = [.. Examples.Select(example => example.Want)];
        _prune = input.GetProperty("prune").GetBoolean();
        _detailSize = input.GetProperty("detail_size").GetInt32();
        _maxCandidates = input.GetProperty("max_candidates").GetInt32();
        Table = t.Table("bank", [], [.. Examples.Select(example => Label(example.Args))]);
        _sizes = t.Table("sizes", [], ["tried", "kept"]);
        int row = Table.AddRow("wanted");
        for (int k = 0; k < _wanted.Length; k++)
        {
            Table.Set(row, k, _wanted[k]);
            Table.Mark(row, k, "target");
        }
    }

    public static Example[] ExamplesOf(JsonElement list) =>
        [.. list.EnumerateArray().Select(item => new Example(
            [.. item.GetProperty("args").EnumerateArray().Select(arg => arg.GetInt32())],
            item.GetProperty("want").GetInt32()))];

    private static int Apply(string op, int a, int b) => op switch
    {
        "+" => a + b,
        "-" => a - b,
        "*" => a * b,
        "max" => a > b ? a : b,
        _ => throw new ArgumentException($"unknown operator: {op}"),
    };

    public string Label(int[] args) => string.Join(", ", _names.Select((name, k) => $"{name}={args[k]}"));

    private static string Bracketed(Expression e) => e.Size == 1 || e.Op == "max" ? e.Text : $"({e.Text})";

    private Expression Combine(string op, int left, int right)
    {
        Expression a = Bank[left];
        Expression b = Bank[right];
        int[] values = new int[Examples.Length];
        for (int k = 0; k < values.Length; k++)
        {
            values[k] = Apply(op, a.Values[k], b.Values[k]);
        }
        string text = op == "max" ? $"max({a.Text}, {b.Text})" : $"{Bracketed(a)} {op} {Bracketed(b)}";
        return new Expression { Text = text, Size = a.Size + b.Size + 1, Values = values, Op = op, Left = left, Right = right };
    }

    /// <summary>The position of a kept expression with exactly these outputs, or -1.</summary>
    private int Twin(int[] values)
    {
        for (int position = 0; position < Bank.Count; position++)
        {
            if (Bank[position].Values.SequenceEqual(values))
            {
                return position;
            }
        }
        return -1;
    }

    /// <summary>Give an expression a row in the table: its output on each example.</summary>
    public void Show(Expression e)
    {
        e.Row = Table.AddRow(e.Text);
        for (int k = 0; k < e.Values.Length; k++)
        {
            Table.Set(e.Row, k, e.Values[k]);
            if (e.Values[k] == _wanted[k])
            {
                Table.Mark(e.Row, k, "done");
            }
        }
    }

    /// <summary>
    /// Judge one candidate by its behaviour: drop it if a kept expression already behaves the same,
    /// otherwise keep it. Returns whether it is the program wanted.
    /// </summary>
    private bool Consider(Expression e, bool detailed)
    {
        _tried++;
        int same = _prune ? Twin(e.Values) : -1;
        if (same != -1)
        {
            if (detailed)
            {
                _t.Set("candidate", $"{e.Text} behaves like {Bank[same].Text}: dropped");
                if (Bank[same].Row != -1)
                {
                    Table.Get(Bank[same].Row, 0);
                }
            }
            return false;
        }
        Bank.Add(e);
        _sized[e.Size].Add(Bank.Count - 1);
        if (detailed)
        {
            _t.Set("candidate", $"{e.Text}: kept");
            Show(e);
        }
        return e.Values.SequenceEqual(_wanted);
    }

    /// <summary>
    /// Build and judge every candidate of one size, in a fixed order, stopping at the program wanted
    /// (returns true) or at the limit on candidates (sets _capped).
    /// </summary>
    private bool Grow(int size, bool detailed)
    {
        if (size == 1)
        {
            for (int k = 0; k < _names.Length; k++)
            {
                int[] values = [.. Examples.Select(example => example.Args[k])];
                if (Consider(new Expression { Text = _names[k], Values = values, Argument = k }, detailed))
                {
                    return true;
                }
            }
            foreach (int constant in _constants)
            {
                int[] values = [.. Examples.Select(_ => constant)];
                if (Consider(new Expression { Text = constant.ToString(), Values = values, Constant = constant }, detailed))
                {
                    return true;
                }
            }
            return false;
        }
        for (int leftSize = 1; leftSize < size - 1; leftSize += 2) // the sizes of the two parts add up to one less
        {
            foreach (int left in _sized[leftSize])
            {
                foreach (int right in _sized[size - 1 - leftSize])
                {
                    foreach (string op in _operators)
                    {
                        if (_tried == _maxCandidates)
                        {
                            _capped = true;
                            return false;
                        }
                        if (Consider(Combine(op, left, right), detailed))
                        {
                            return true;
                        }
                    }
                }
            }
        }
        return false;
    }

    /// <summary>
    /// Grow expressions by size until one produces every wanted output. Returns its position in the
    /// bank, or -1 if the size limit or the limit on candidates is reached first.
    /// </summary>
    public int Search(int maxSize)
    {
        _sized = [.. Enumerable.Range(0, maxSize + 1).Select(_ => new List<int>())];
        for (int size = 1; size <= maxSize; size += 2) // a binary operator joins two odd sizes into an odd size
        {
            int row = _sizes.AddRow($"size {size}");
            int triedBefore = _tried;
            int keptBefore = Bank.Count;
            bool found = Grow(size, size <= _detailSize);
            _sizes.Set(row, 0, _tried - triedBefore);
            _sizes.Set(row, 1, Bank.Count - keptBefore);
            _t.Set("tried", _tried);
            _t.Set("kept", Bank.Count);
            if (found)
            {
                return Bank.Count - 1;
            }
            if (_capped)
            {
                _t.Note($"Stopped at the limit of {_tried} candidates, part of the way through size {size}");
                return -1;
            }
            if (size == _detailSize && size < maxSize)
            {
                _t.Note("Larger sizes are built the same way: from here on only their counts are shown");
            }
        }
        _t.Note($"No expression of size {maxSize} or less fits the examples");
        return -1;
    }

    /// <summary>Run a kept expression on inputs it was not built from.</summary>
    public int Value(int position, int[] args)
    {
        Expression e = Bank[position];
        if (e.Argument != -1)
        {
            return args[e.Argument];
        }
        if (e.Op == "")
        {
            return e.Constant;
        }
        return Apply(e.Op, Value(e.Left, args), Value(e.Right, args));
    }

    /// <summary>
    /// Search for a program, then run it on the held-out examples. Returns the search and the bank
    /// position of the program found, or -1.
    /// </summary>
    public static (ProgramSynthesis Search, int Found) Synthesise(JsonElement input, Tracer t)
    {
        t.Legend("target", "Wanted");
        t.Legend("done", "Matches");
        t.Legend("path", "Found");
        t.Legend("frontier", "Wrong");
        var search = new ProgramSynthesis(input, t);
        Example[] heldOut = ExamplesOf(input.GetProperty("held_out"));
        List<string> labels = [.. search.Examples.Select(example => search.Label(example.Args))];
        labels.AddRange(heldOut.Select(example => $"held out: {search.Label(example.Args)}"));
        TracedGrid check = t.Table("examples", labels, ["want", "got"]);
        Example[] all = [.. search.Examples, .. heldOut];
        for (int k = 0; k < all.Length; k++)
        {
            check.Set(k, 0, all[k].Want);
        }
        int found = search.Search(input.GetProperty("max_size").GetInt32());
        t.Set("candidate", null);
        if (found == -1)
        {
            return (search, found);
        }
        Expression program = search.Bank[found];
        if (program.Row == -1)
        {
            search.Show(program);
        }
        for (int k = 0; k < search.Examples.Length; k++)
        {
            search.Table.Mark(program.Row, k, "path");
        }
        t.Note($"{program.Text} gives the wanted output on every example, and nothing smaller does");
        int wrong = 0;
        for (int k = 0; k < all.Length; k++)
        {
            int got = search.Value(found, all[k].Args);
            check.Set(k, 1, got);
            check.Mark(k, 1, got == all[k].Want ? "done" : "frontier");
            if (got != all[k].Want)
            {
                wrong++;
            }
        }
        if (wrong > 0)
        {
            t.Note($"But it is wrong on {wrong} of the {heldOut.Length} held-out examples: "
                + "it fits what it was shown, and that was not enough to pin the intended program down");
        }
        else if (heldOut.Length > 0)
        {
            t.Note($"It is right on the {heldOut.Length} held-out examples as well");
        }
        return (search, found);
    }

    public static void Run(JsonElement input, Tracer t) => Synthesise(input, t);
}
