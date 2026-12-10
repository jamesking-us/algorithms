// Earley parsing: decide whether a context-free grammar derives a string, filling one chart column of dotted rules per position.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class EarleyParser
{
    /// <summary>Capital letters are nonterminals; every other character is a terminal.</summary>
    public static bool IsNonterminal(char symbol) => symbol >= 'A' && symbol <= 'Z';

    /// <summary>
    /// A grammar given as rules (head, body), where the head is a capital letter and the body a
    /// non-empty string of symbols. The head of the first rule is the start symbol.
    /// An item is a rule with a dot in its body, saying how much of the body has been read, and an
    /// origin, the position where reading the rule began. Column k of the chart holds the items that
    /// are possible after reading the first k characters. The table has one row for each dotted rule
    /// and one column for each position; a cell lists the origins of the items it holds.
    /// </summary>
    public sealed class Parser
    {
        private readonly List<(char Head, string Body)> _rules;
        private readonly TracedText _words;
        private readonly Tracer _t;
        private readonly int _n;
        private readonly List<int> _firstRow = []; // the row of each rule with the dot at the start
        private readonly List<string> _labels = [];
        private readonly TracedGrid _chart;
        private readonly TracedSymbolStack _agenda;
        private readonly List<(int Rule, int Dot, int Origin)> _pending = []; // the agenda's items
        private readonly List<(int Rule, int Dot, int Origin)>[] _columns; // items in the order added
        private readonly List<int>[,] _origins; // by row, then column

        public Parser(List<(char Head, string Body)> rules, TracedText words, Tracer t)
        {
            _rules = rules;
            _words = words;
            _t = t;
            _n = words.Length;
            foreach (var (head, body) in rules)
            {
                _firstRow.Add(_labels.Count);
                for (int dot = 0; dot <= body.Length; dot++)
                {
                    _labels.Add($"{head}→{body[..dot]}·{body[dot..]}");
                }
            }
            _chart = t.Table("chart", _labels, Enumerable.Range(0, _n + 1).Select(k => k.ToString()).ToList());
            _agenda = t.SymbolStack("agenda");
            _columns = Enumerable.Range(0, _n + 1).Select(_ => new List<(int, int, int)>()).ToArray();
            _origins = new List<int>[_labels.Count, _n + 1];
            for (int r = 0; r < _labels.Count; r++)
            {
                for (int k = 0; k <= _n; k++) _origins[r, k] = [];
            }
        }

        private int Row(int rule, int dot) => _firstRow[rule] + dot;

        private string Name(int rule, int dot, int origin) => $"({_labels[Row(rule, dot)]}, {origin})";

        /// <summary>Put an item into a column of the chart, unless it is there already.</summary>
        private void Add(int rule, int dot, int origin, int column, int current)
        {
            int row = Row(rule, dot);
            if (_origins[row, column].Contains(origin)) return;
            _origins[row, column].Add(origin);
            _columns[column].Add((rule, dot, origin));
            _chart.SetText(row, column, string.Join(",", _origins[row, column].Order()));
            if (column == current)
            {
                _agenda.Push(Name(rule, dot, origin));
                _pending.Add((rule, dot, origin));
            }
        }

        public bool Parse()
        {
            char start = _rules[0].Head;
            for (int r = 0; r < _rules.Count; r++)
            {
                if (_rules[r].Head == start) Add(r, 0, 0, 0, 0);
            }
            for (int k = 0; k <= _n; k++)
            {
                if (k > 0)
                {
                    _words.Pointer("k", k);
                    foreach (var (rule, dot, origin) in _columns[k]) // the items the scans put here wait their turn
                    {
                        _agenda.Push(Name(rule, dot, origin));
                        _pending.Add((rule, dot, origin));
                    }
                }
                while (!_agenda.IsEmpty)
                {
                    _agenda.Pop();
                    var (rule, dot, origin) = _pending[^1];
                    _pending.RemoveAt(_pending.Count - 1);
                    int row = Row(rule, dot);
                    _chart.Mark(row, k, "active");
                    string body = _rules[rule].Body;
                    if (dot == body.Length)
                    {
                        Complete(rule, origin, k);
                    }
                    else if (IsNonterminal(body[dot]))
                    {
                        Predict(body[dot], k);
                    }
                    else if (k < _n)
                    {
                        Scan(rule, dot, origin, k);
                    }
                    _chart.Mark(row, k, "visited");
                }
                if (k < _n)
                {
                    if (_columns[k + 1].Count == 0)
                    {
                        _words.Mark(k, "rejected");
                        _t.Note($"No item in column {k} can read '{_words.Peek(k)}': the input is rejected there");
                        return false;
                    }
                    _words.Mark(k, "done");
                }
            }
            return Accept(start);
        }

        /// <summary>The dot is before a nonterminal: every rule for it may begin here.</summary>
        private void Predict(char symbol, int k)
        {
            for (int r = 0; r < _rules.Count; r++)
            {
                if (_rules[r].Head == symbol) Add(r, 0, k, k, k);
            }
        }

        /// <summary>The dot is before a terminal: if the next character is that terminal, step over it into the next column.</summary>
        private void Scan(int rule, int dot, int origin, int k)
        {
            if (_words.Get(k) == _rules[rule].Body[dot]) Add(rule, dot + 1, origin, k + 1, k);
        }

        /// <summary>A rule was read in full from origin to k: every item at origin waiting for its head steps over it.</summary>
        private void Complete(int rule, int origin, int k)
        {
            char head = _rules[rule].Head;
            foreach (var (waiting, dot, start) in _columns[origin].ToList())
            {
                string body = _rules[waiting].Body;
                if (dot < body.Length && body[dot] == head)
                {
                    _chart.Get(Row(waiting, dot), origin);
                    Add(waiting, dot + 1, start, k, k);
                }
            }
        }

        /// <summary>Accepted if the last column holds a rule for the start symbol read in full from position 0.</summary>
        private bool Accept(char start)
        {
            bool accepted = false;
            for (int r = 0; r < _rules.Count; r++)
            {
                int row = Row(r, _rules[r].Body.Length);
                if (_rules[r].Head == start && _origins[row, _n].Contains(0))
                {
                    _chart.Mark(row, _n, "path");
                    accepted = true;
                }
            }
            if (accepted)
            {
                _t.Note($"Column {_n} holds a rule for {start} read in full from position 0: the input is accepted");
            }
            else
            {
                _t.Note($"Column {_n} holds no rule for {start} read in full from position 0: the input is rejected");
            }
            return accepted;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Being processed");
        t.Legend("visited", "Processed");
        t.Legend("path", "Accepting item");
        var rules = input.GetProperty("rules").EnumerateArray()
            .Select(rule => (rule[0].GetString()![0], rule[1].GetString()!)).ToList();
        TracedText words = t.Text("input", input.GetProperty("input").GetString()!);
        var parser = new Parser(rules, words, t);
        bool accepted = parser.Parse();
        t.Set("accepted", accepted ? "yes" : "no");
    }
}
