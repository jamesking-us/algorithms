// CYK parsing: decide whether a grammar in Chomsky normal form derives a sentence, shortest pieces first.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class CykParsing
{
    /// <summary>A rule head -> left right, as indices into the nonterminals.</summary>
    public readonly record struct Binary(int Head, int Left, int Right);

    /// <summary>A rule head -> terminal.</summary>
    public readonly record struct Unary(int Head, char Terminal);

    /// <summary>
    /// A grammar in Chomsky normal form. Every rule is either A -> B C (binary, as indices into
    /// the nonterminals) or A -> a (unary: a nonterminal index and one character). The first
    /// nonterminal is the start symbol.
    /// </summary>
    private sealed class Parser
    {
        private readonly Tracer _t;
        private readonly IReadOnlyList<string> _nonterminals;
        private readonly List<Binary> _binary;
        private readonly List<Unary> _unary;
        private readonly int _n;
        private readonly TracedGrid _derives;
        private readonly TracedText _words;

        public Parser(Tracer t, IReadOnlyList<string> nonterminals, List<Binary> binary, List<Unary> unary, string sentence)
        {
            (_t, _nonterminals, _binary, _unary, _n) = (t, nonterminals, binary, unary, sentence.Length);
            // One row per nonterminal and one column per piece of the sentence, shortest pieces first.
            // A 1 in row A, column "aab" means that A derives "aab".
            var pieces = new List<string>();
            for (int length = 1; length <= _n; length++)
            {
                for (int start = 0; start + length <= _n; start++)
                {
                    pieces.Add(sentence.Substring(start, length));
                }
            }
            _derives = t.Table("derives", nonterminals, pieces);
            _words = t.Text("sentence", sentence);
        }

        /// <summary>The column of the piece that starts at <paramref name="start"/> and is <paramref name="length"/> characters long.</summary>
        private int Column(int start, int length)
        {
            int before = 0;
            for (int shorter = 1; shorter < length; shorter++)
            {
                before += _n - shorter + 1; // the number of pieces that are `shorter` long
            }
            return before + start;
        }

        /// <summary>Fill the table and report whether the start symbol derives the whole sentence.</summary>
        public bool Parse()
        {
            for (int start = 0; start < _n; start++)
            {
                char ch = _words.Get(start);
                foreach (Unary rule in _unary)
                {
                    if (rule.Terminal == ch)
                    {
                        _derives.Set(rule.Head, Column(start, 1), 1);
                    }
                }
            }

            for (int length = 2; length <= _n; length++)
            {
                for (int start = 0; start + length <= _n; start++)
                {
                    int piece = Column(start, length);
                    for (int split = 1; split < length; split++) // the first `split` characters, then the rest
                    {
                        _words.Range("left", start, start + split - 1);
                        _words.Range("right", start + split, start + length - 1);
                        int first = Column(start, split);
                        int rest = Column(start + split, length - split);
                        foreach (Binary rule in _binary)
                        {
                            if (_derives.Value(rule.Head, piece) == 0 && _derives.Get(rule.Left, first) == 1
                                && _derives.Get(rule.Right, rest) == 1)
                            {
                                _derives.Set(rule.Head, piece, 1); // head -> left right fits this split
                            }
                        }
                    }
                }
            }
            _words.Range("left", 1, 0);
            _words.Range("right", 1, 0);

            int whole = Column(0, _n);
            if (_derives.Value(0, whole) == 0)
            {
                _derives.Mark(0, whole, "rejected");
                _t.Set("accepted", "no");
                return false;
            }
            _t.Set("accepted", "yes");
            TracedNodes tree = _t.Nodes("parse tree", "tree");
            Grow(tree, tree.Create(0, _nonterminals[0]), 0, 0, _n);
            return true;
        }

        /// <summary>Hang below <paramref name="node"/> one way in which nonterminal <paramref name="head"/> derives the piece, and mark the cells it uses.</summary>
        private void Grow(TracedNodes tree, TracedNode node, int head, int start, int length)
        {
            _derives.Mark(head, Column(start, length), "path");
            if (length == 1)
            {
                node.SetChildren([tree.Create(0, _words.Peek(start).ToString())]);
                return;
            }
            for (int split = 1; split < length; split++)
            {
                int first = Column(start, split);
                int rest = Column(start + split, length - split);
                foreach (Binary rule in _binary)
                {
                    if (rule.Head == head && _derives.Value(rule.Left, first) == 1 && _derives.Value(rule.Right, rest) == 1)
                    {
                        TracedNode leftNode = tree.Create(0, _nonterminals[rule.Left]);
                        TracedNode rightNode = tree.Create(0, _nonterminals[rule.Right]);
                        node.SetChildren([leftNode, rightNode]);
                        Grow(tree, leftNode, rule.Left, start, split);
                        Grow(tree, rightNode, rule.Right, start + split, length - split);
                        return;
                    }
                }
            }
        }
    }

    /// <summary>The grammar in one line, such as "S -> A B | B C; A -> a".</summary>
    public static string Describe(IReadOnlyList<string> nonterminals, List<Binary> binary, List<Unary> unary)
    {
        var lines = new List<string>();
        for (int k = 0; k < nonterminals.Count; k++)
        {
            var options = binary.Where(rule => rule.Head == k)
                .Select(rule => nonterminals[rule.Left] + " " + nonterminals[rule.Right])
                .Concat(unary.Where(rule => rule.Head == k).Select(rule => rule.Terminal.ToString()))
                .ToList();
            if (options.Count > 0)
            {
                lines.Add(nonterminals[k] + " -> " + string.Join(" | ", options));
            }
        }
        return string.Join("; ", lines);
    }

    /// <summary>
    /// Does the grammar derive the sentence? Rules come as names: ["S", "A", "B"] is S -> A B and
    /// ["A", "a"] is A -> a. The sentence has at least one character.
    /// </summary>
    public static bool Cyk(List<string> nonterminals, List<string[]> binary, List<string[]> unary, string sentence, Tracer t)
    {
        List<Binary> binaryRules = binary
            .Select(r => new Binary(nonterminals.IndexOf(r[0]), nonterminals.IndexOf(r[1]), nonterminals.IndexOf(r[2])))
            .ToList();
        List<Unary> unaryRules = unary.Select(r => new Unary(nonterminals.IndexOf(r[0]), r[1][0])).ToList();
        t.Note("Grammar: " + Describe(nonterminals, binaryRules, unaryRules));
        return new Parser(t, nonterminals, binaryRules, unaryRules, sentence).Parse();
    }

    public static void Run(JsonElement input, Tracer t) =>
        Cyk(Strings(input.GetProperty("nonterminals")), Rules(input.GetProperty("binary")),
            Rules(input.GetProperty("unary")), input.GetProperty("sentence").GetString()!, t);

    private static List<string> Strings(JsonElement list) => list.EnumerateArray().Select(v => v.GetString()!).ToList();

    private static List<string[]> Rules(JsonElement list) => list.EnumerateArray().Select(r => Strings(r).ToArray()).ToList();
}
