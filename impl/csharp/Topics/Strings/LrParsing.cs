// LR parsing: build the SLR(1) table of a grammar from its LR(0) item sets, then parse by shifting
// tokens onto a stack and reducing the top of the stack by a rule whenever the table says so.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class LrParsing
{
    /// <summary>Capital letters are nonterminals; every other character is a terminal.</summary>
    private static bool IsNonterminal(char symbol) => symbol >= 'A' && symbol <= 'Z';

    /// <summary>
    /// The SLR(1) parsing table of a grammar.
    ///
    /// The grammar is given as rules (head, body) with a non-empty body; the head of the first is the
    /// start symbol S. Rule 0, S' -> S, is added in front. An item (rule, dot) is a rule with a mark
    /// in its body that says how much of it has been read; a state is a set of items.
    ///
    /// Action[state][terminal] is "s7" (shift and go to state 7), "r3" (reduce by rule 3), "acc" or
    /// "" (error); Goto[state][nonterminal] is a state or -1. A cell that would need two different
    /// actions is a conflict.
    /// </summary>
    public sealed class Table
    {
        private readonly Tracer _t;
        private readonly List<List<(int Rule, int Dot)>> _states = [];
        private readonly List<List<(int Rule, int Dot)>> _kernels = [];
        private readonly List<List<(char Symbol, int Target)>> _moves = []; // from each state: where a symbol leads
        private readonly bool[][] _follow;

        public List<(string Head, string Body)> Rules { get; }
        public List<char> Terminals { get; } = [];
        public List<char> Nonterminals { get; } = [];
        public List<string[]> Action { get; } = [];
        public List<int[]> Goto { get; } = [];
        /// <summary>(state, terminal, one action, the other).</summary>
        public List<(int State, char Terminal, string First, string Second)> Conflicts { get; } = [];
        public TracedGrid? Grid { get; private set; }

        public Table(List<(string Head, string Body)> rules, Tracer t)
        {
            _t = t;
            string start = rules[0].Head;
            Rules = [(start + "'", start), .. rules];
            foreach ((string head, string body) in rules)
            {
                if (head.Length != 1 || !IsNonterminal(head[0]))
                {
                    throw new ArgumentException("the head of a rule must be one capital letter");
                }
                if (body == "" || body.Contains('$'))
                {
                    throw new ArgumentException(
                        "the body of a rule must not be empty or contain $, which marks the end of the input");
                }
                if (!Nonterminals.Contains(head[0]))
                {
                    Nonterminals.Add(head[0]);
                }
            }
            foreach ((_, string body) in rules)
            {
                foreach (char symbol in body)
                {
                    if (!IsNonterminal(symbol) && !Terminals.Contains(symbol))
                    {
                        Terminals.Add(symbol);
                    }
                    if (IsNonterminal(symbol) && !Nonterminals.Contains(symbol))
                    {
                        throw new ArgumentException($"{symbol} has no rule");
                    }
                }
            }
            Terminals.Add('$'); // the end of the input
            BuildStates();
            _follow = FollowSets();
        }

        public string RuleText(int rule) => $"{Rules[rule].Head} → {Rules[rule].Body}";

        private string ItemText((int Rule, int Dot) item)
        {
            (string head, string body) = Rules[item.Rule];
            return $"{head}→{body[..item.Dot]}·{body[item.Dot..]}";
        }

        /// <summary>
        /// A dot before a nonterminal means one of its rules may start here: add each with the dot in front.
        /// </summary>
        private List<(int Rule, int Dot)> Closure(List<(int Rule, int Dot)> kernel)
        {
            List<(int Rule, int Dot)> items = [.. kernel];
            for (int k = 0; k < items.Count; k++)
            {
                (int rule, int dot) = items[k];
                string body = Rules[rule].Body;
                if (dot < body.Length && IsNonterminal(body[dot]))
                {
                    for (int r = 1; r < Rules.Count; r++)
                    {
                        if (Rules[r].Head[0] == body[dot] && !items.Contains((r, 0)))
                        {
                            items.Add((r, 0));
                        }
                    }
                }
            }
            return items;
        }

        /// <summary>The LR(0) automaton: from each state, moving the dot over a symbol leads to another state.</summary>
        private void BuildStates()
        {
            _kernels.Add([(0, 0)]);
            _states.Add(Closure(_kernels[0]));
            for (int k = 0; k < _states.Count; k++)
            {
                List<(int Rule, int Dot)> items = _states[k];
                List<char> symbols = [];
                foreach ((int rule, int dot) in items)
                {
                    string body = Rules[rule].Body;
                    if (dot < body.Length && !symbols.Contains(body[dot]))
                    {
                        symbols.Add(body[dot]);
                    }
                }
                List<(char Symbol, int Target)> moves = [];
                foreach (char symbol in symbols)
                {
                    List<(int Rule, int Dot)> kernel = items
                        .Where(item => item.Dot < Rules[item.Rule].Body.Length && Rules[item.Rule].Body[item.Dot] == symbol)
                        .Select(item => (item.Rule, item.Dot + 1))
                        .OrderBy(item => item.Rule).ThenBy(item => item.Item2)
                        .ToList();
                    int target = _kernels.FindIndex(known => known.SequenceEqual(kernel));
                    if (target == -1)
                    {
                        target = _kernels.Count;
                        _kernels.Add(kernel);
                        _states.Add(Closure(kernel));
                    }
                    moves.Add((symbol, target));
                }
                _moves.Add(moves);
            }
        }

        /// <summary>
        /// follow[A][a]: terminal a can come directly after nonterminal A in some sentence.
        ///
        /// No rule has an empty body, so what a symbol can start with is simple: a terminal starts with
        /// itself, a nonterminal with whatever the first symbol of one of its rules starts with.
        /// </summary>
        private bool[][] FollowSets()
        {
            int count = Nonterminals.Count;
            int width = Terminals.Count;
            bool[][] first = Enumerable.Range(0, count).Select(_ => new bool[width]).ToArray();
            bool changed = true;
            while (changed)
            {
                changed = false;
                foreach ((string head, string body) in Rules.Skip(1))
                {
                    int a = Nonterminals.IndexOf(head[0]);
                    for (int x = 0; x < width; x++)
                    {
                        bool starts = IsNonterminal(body[0])
                            ? first[Nonterminals.IndexOf(body[0])][x]
                            : body[0] == Terminals[x];
                        if (starts && !first[a][x])
                        {
                            first[a][x] = true;
                            changed = true;
                        }
                    }
                }
            }
            bool[][] follow = Enumerable.Range(0, count).Select(_ => new bool[width]).ToArray();
            follow[0][width - 1] = true; // the end of the input can follow the start symbol
            changed = true;
            while (changed)
            {
                changed = false;
                foreach ((string head, string body) in Rules.Skip(1))
                {
                    int a = Nonterminals.IndexOf(head[0]);
                    for (int k = 0; k < body.Length; k++)
                    {
                        if (!IsNonterminal(body[k]))
                        {
                            continue;
                        }
                        int b = Nonterminals.IndexOf(body[k]);
                        for (int x = 0; x < width; x++)
                        {
                            bool after;
                            if (k + 1 == body.Length)
                            {
                                after = follow[a][x];
                            }
                            else if (IsNonterminal(body[k + 1]))
                            {
                                after = first[Nonterminals.IndexOf(body[k + 1])][x];
                            }
                            else
                            {
                                after = body[k + 1] == Terminals[x];
                            }
                            if (after && !follow[b][x])
                            {
                                follow[b][x] = true;
                                changed = true;
                            }
                        }
                    }
                }
            }
            return follow;
        }

        /// <summary>
        /// Write the table. A move over a terminal is a shift, a move over a nonterminal a goto, and an
        /// item with the dot at its end a reduction on every terminal that can follow its head. Returns
        /// the number of conflicts.
        /// </summary>
        public int Fill()
        {
            List<string> rows = [];
            for (int k = 0; k < _states.Count; k++)
            {
                rows.Add($"{k}: " + string.Join("  ", _kernels[k].Select(ItemText)));
            }
            TracedGrid grid = _t.Table("table", rows, Terminals.Concat(Nonterminals).Select(s => s.ToString()).ToList());
            Grid = grid;
            for (int k = 0; k < _states.Count; k++)
            {
                Action.Add(Enumerable.Repeat("", Terminals.Count).ToArray());
                Goto.Add(Enumerable.Repeat(-1, Nonterminals.Count).ToArray());
                foreach ((char symbol, int target) in _moves[k])
                {
                    if (IsNonterminal(symbol))
                    {
                        int column = Nonterminals.IndexOf(symbol);
                        Goto[k][column] = target;
                        grid.Set(k, Terminals.Count + column, target);
                    }
                    else
                    {
                        Put(grid, k, Terminals.IndexOf(symbol), $"s{target}");
                    }
                }
                foreach ((int rule, int dot) in _states[k])
                {
                    if (dot < Rules[rule].Body.Length)
                    {
                        continue;
                    }
                    if (rule == 0)
                    {
                        Put(grid, k, Terminals.Count - 1, "acc");
                        continue;
                    }
                    int a = Nonterminals.IndexOf(Rules[rule].Head[0]);
                    for (int x = 0; x < Terminals.Count; x++)
                    {
                        if (_follow[a][x])
                        {
                            Put(grid, k, x, $"r{rule}");
                        }
                    }
                }
            }
            return Conflicts.Count;
        }

        /// <summary>Enter an action. A cell that already holds another one is a conflict; the first stays.</summary>
        private void Put(TracedGrid grid, int state, int column, string action)
        {
            string existing = Action[state][column];
            if (existing == "")
            {
                Action[state][column] = action;
                grid.SetText(state, column, action);
                return;
            }
            Conflicts.Add((state, Terminals[column], existing, action));
            grid.SetText(state, column, $"{existing[0]}/{action[0]}");
            grid.Mark(state, column, "target");
            string both = existing == "acc" ? "accept"
                : existing[0] == 's' ? "shift"
                : $"reduce by {RuleText(int.Parse(existing[1..]))}";
            _t.Note($"Conflict in state {state} on {Terminals[column]}: {both}, or reduce by "
                + $"{RuleText(int.Parse(action[1..]))}? One lookahead token cannot decide");
        }
    }

    /// <summary>A node of the parse tree: a symbol and, for a nonterminal, the nodes of the rule's body.</summary>
    public sealed record Tree(string Symbol, List<Tree> Kids, TracedNode View);

    /// <summary>A shift-reduce parser driven by a table without conflicts.</summary>
    public sealed class Parser(Table table, TracedText words, Tracer t)
    {
        public int ErrorAt { get; private set; } = -1;
        public Tree? Root { get; private set; }

        /// <summary>
        /// The state on top of the stack and the next token select an action, until the table says
        /// accept or has no entry. Returns whether the input is a sentence of the grammar.
        /// </summary>
        public bool Parse()
        {
            TracedGrid grid = table.Grid!;
            TracedStack states = t.Stack("states");
            TracedSymbolStack symbols = t.SymbolStack("symbols");
            TracedNodes nodes = t.Nodes("parse tree", "tree");
            List<Tree> forest = []; // the tree of each symbol on the stack
            states.Push(0);
            int position = 0;
            while (true)
            {
                words.Pointer("next", position);
                char token = words.Peek(position);
                int state = states.Top;
                int column = table.Terminals.IndexOf(token);
                string action = "";
                if (column != -1)
                {
                    grid.Get(state, column);
                    action = table.Action[state][column];
                }
                if (action == "acc")
                {
                    Root = forest[^1];
                    Root.View.Mark("done");
                    t.Note("The whole input has been reduced to the start symbol: accepted");
                    return true;
                }
                if (action == "")
                {
                    ErrorAt = position;
                    words.Mark(position, "target");
                    IEnumerable<char> expected = table.Terminals.Where((_, x) => table.Action[state][x] != "");
                    string found = position == words.Length - 1 ? "the end of the input" : $"'{token}'";
                    t.Note($"Syntax error at position {position + 1}: found {found}, expected "
                        + string.Join(" or ", expected));
                    return false;
                }
                if (action[0] == 's')
                {
                    symbols.Push(token.ToString());
                    states.Push(int.Parse(action[1..]));
                    forest.Add(new Tree(token.ToString(), [], nodes.Create(0, token.ToString())));
                    words.Mark(position, "done");
                    position++;
                    continue;
                }
                int rule = int.Parse(action[1..]);
                (string head, string body) = table.Rules[rule];
                t.Set("reduce", table.RuleText(rule));
                List<Tree> kids = forest.GetRange(forest.Count - body.Length, body.Length);
                for (int k = 0; k < body.Length; k++)
                {
                    symbols.Pop();
                    states.Pop();
                    forest.RemoveAt(forest.Count - 1);
                }
                Tree parent = new(head, kids, nodes.Create(0, head));
                for (int k = 0; k < body.Length; k++)
                {
                    parent.View.SetChild(k.ToString(), kids[k].View);
                }
                int exposed = states.Top;
                int gotoColumn = table.Nonterminals.IndexOf(head[0]);
                grid.Get(exposed, table.Terminals.Count + gotoColumn);
                symbols.Push(head);
                states.Push(table.Goto[exposed][gotoColumn]);
                forest.Add(parent);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Conflict or syntax error");
        t.Legend("done", "Read");
        List<(string Head, string Body)> rules = input.GetProperty("rules").EnumerateArray()
            .Select(rule => (rule[0].GetString()!, rule[1].GetString()!))
            .ToList();
        if (rules.Count == 0)
        {
            throw new ArgumentException("a grammar needs at least one rule");
        }
        string sentence = input.GetProperty("input").GetString()!;
        if (sentence.Contains('$'))
        {
            throw new ArgumentException("$ marks the end of the input and cannot be part of it");
        }
        TracedText words = t.Text("input", sentence + "$");
        var table = new Table(rules, t);
        for (int rule = 1; rule < table.Rules.Count; rule++)
        {
            t.Set($"rule {rule}", table.RuleText(rule));
        }
        int conflicts = table.Fill();
        if (conflicts > 0)
        {
            t.Note($"{conflicts} conflict{(conflicts == 1 ? "" : "s")}: a cell of the table would need two actions, "
                + "so the grammar is not SLR(1) and no parser can be built from it");
            t.Set("accepted", "no parser");
            return;
        }
        var parser = new Parser(table, words, t);
        bool accepted = parser.Parse();
        t.Set("accepted", accepted ? "yes" : "no");
    }
}
