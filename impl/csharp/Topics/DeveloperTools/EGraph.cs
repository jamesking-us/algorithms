// E-graphs and equality saturation: keep every form of an expression that the rewrite rules can reach
// in one shared structure, instead of committing to one rewrite at a time, and then pick the cheapest.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class EGraph
{
    /// <summary>The cost of a class no term has been found for yet.</summary>
    private const int Unknown = 1_000_000;

    /// <summary>
    /// An expression or a pattern: an operator with arguments, or a leaf. A leaf whose name starts
    /// with `?` is a pattern variable, which matches anything.
    /// </summary>
    public sealed record Term(string Op, List<Term> Kids)
    {
        public bool IsVariable => Op.StartsWith('?');
    }

    /// <summary>The term that starts at token `at`, which is left at the token after it.</summary>
    private static Term Read(string[] tokens, ref int at)
    {
        if (at >= tokens.Length || tokens[at] == ")")
        {
            throw new ArgumentException("a term is missing");
        }
        if (tokens[at] != "(")
        {
            return new Term(tokens[at++], []);
        }
        if (at + 1 >= tokens.Length || tokens[at + 1] == "(" || tokens[at + 1] == ")")
        {
            throw new ArgumentException("an operator is missing");
        }
        Term term = new(tokens[at + 1], []);
        at += 2;
        while (at < tokens.Length && tokens[at] != ")")
        {
            term.Kids.Add(Read(tokens, ref at));
        }
        if (at == tokens.Length)
        {
            throw new ArgumentException("a closing bracket is missing");
        }
        at++;
        return term;
    }

    /// <summary>
    /// `(* a 2)` is a * 2: an operator and then its arguments, in brackets. A bare word is a leaf.
    /// </summary>
    public static Term Parse(string source)
    {
        string[] tokens = source.Replace("(", " ( ").Replace(")", " ) ")
            .Split(' ', StringSplitOptions.RemoveEmptyEntries);
        int at = 0;
        Term term = Read(tokens, ref at);
        if (at != tokens.Length)
        {
            throw new ArgumentException("there is text after the end of the term");
        }
        return term;
    }

    public static string Show(Term term) =>
        term.Kids.Count == 0
            ? term.Op
            : string.Join($" {term.Op} ", term.Kids.Select(kid => kid.Kids.Count == 0 ? Show(kid) : $"({Show(kid)})"));

    private static bool Same(Term a, Term b) =>
        a.Op == b.Op && a.Kids.Count == b.Kids.Count && a.Kids.Zip(b.Kids, Same).All(equal => equal);

    public sealed record Rule(string Name, Term Lhs, Term Rhs);

    /// <summary>What one operator costs; anything the table does not list, such as a leaf, costs 1.</summary>
    private static int CostOf(string op, JsonElement costs) =>
        costs.TryGetProperty(op, out JsonElement cost) ? cost.GetInt32() : 1;

    public static int TermCost(Term term, JsonElement costs) =>
        CostOf(term.Op, costs) + term.Kids.Sum(kid => TermCost(kid, costs));

    /// <summary>The number of operators and leaves in a term.</summary>
    private static int TermSize(Term term) => 1 + term.Kids.Sum(TermSize);

    // -- rewriting one term at a time ------------------------------------------------------

    /// <summary>Whether the pattern fits the term, binding the pattern's variables in `bound`.</summary>
    private static bool MatchTerm(Term pattern, Term term, Dictionary<string, Term> bound)
    {
        if (pattern.IsVariable)
        {
            if (bound.TryGetValue(pattern.Op, out Term? known))
            {
                return Same(known, term);
            }
            bound[pattern.Op] = term;
            return true;
        }
        if (pattern.Op != term.Op || pattern.Kids.Count != term.Kids.Count)
        {
            return false;
        }
        for (int k = 0; k < pattern.Kids.Count; k++)
        {
            if (!MatchTerm(pattern.Kids[k], term.Kids[k], bound))
            {
                return false;
            }
        }
        return true;
    }

    private static Term Substitute(Term pattern, Dictionary<string, Term> bound) =>
        pattern.IsVariable
            ? bound[pattern.Op]
            : new Term(pattern.Op, pattern.Kids.Select(kid => Substitute(kid, bound)).ToList());

    /// <summary>Apply the rule at the first place it fits, looking at a term before its arguments.</summary>
    private static Term? RewriteFirst(Term term, Rule rule)
    {
        Dictionary<string, Term> bound = new();
        if (MatchTerm(rule.Lhs, term, bound))
        {
            return Substitute(rule.Rhs, bound);
        }
        for (int k = 0; k < term.Kids.Count; k++)
        {
            Term? changed = RewriteFirst(term.Kids[k], rule);
            if (changed is not null)
            {
                List<Term> kids = [.. term.Kids];
                kids[k] = changed;
                return new Term(term.Op, kids);
            }
        }
        return null;
    }

    /// <summary>
    /// Rewrite destructively: at each step apply the first rule in the list that fits anywhere, and
    /// forget the term it replaced. Stops when no rule fits or after maxSteps steps.
    /// </summary>
    public static Term Greedy(Term term, List<Rule> rules, int maxSteps, Tracer t)
    {
        TracedText strip = t.Text("rewriting", Show(term).Replace(" ", ""));
        for (int step = 1; step <= maxSteps; step++)
        {
            Term? changed = null;
            foreach (Rule rule in rules)
            {
                changed = RewriteFirst(term, rule);
                if (changed is not null)
                {
                    t.Set("greedy step", $"{step}: {rule.Name}");
                    break;
                }
            }
            if (changed is null)
            {
                t.Note($"No rule fits {Show(term)}: rewriting one step at a time ends here");
                return term;
            }
            strip.Splice(0, strip.Length, Show(changed).Replace(" ", ""));
            term = changed;
        }
        t.Note($"Stopped after {maxSteps} steps with a rule still fitting");
        return term;
    }

    // -- the e-graph -----------------------------------------------------------------------

    /// <summary>
    /// E-nodes grouped into e-classes of equal terms.
    ///
    /// E-node i has an operator and argument classes. _parent is a union-find forest over the node
    /// numbers: a class is named by the smallest node in it, and Find(i) gives the class of node i.
    /// _memo maps an operator with its argument classes to the node that already stands for it, so
    /// the same term is never stored twice (hash-consing).
    /// </summary>
    public sealed class Graph
    {
        private readonly Tracer _t;
        private readonly JsonElement _costs;
        private readonly int _maxNodes;
        private readonly List<string> _op = [];
        private readonly List<List<int>> _args = [];
        private readonly List<int> _parent = [];
        private readonly List<bool> _alive = []; // false for a node that has become a copy of an earlier one
        private readonly List<int> _shown = []; // the class each row of the table shows
        private Dictionary<string, int> _memo = new();
        private bool _full;
        private readonly TracedGrid _table;

        public Graph(JsonElement costs, int maxNodes, Tracer t)
        {
            _t = t;
            _costs = costs;
            _maxNodes = maxNodes;
            _table = t.Table("e-nodes", [], ["class", "cost"]);
        }

        public int Size => _op.Count;

        public int Find(int a)
        {
            while (_parent[a] != a)
            {
                _parent[a] = _parent[_parent[a]];
                a = _parent[a];
            }
            return a;
        }

        private string Key(string op, List<int> args) => $"{op}({string.Join(",", args.Select(Find))})";

        /// <summary>
        /// The class of the term `op(args)`, adding a node for it unless one exists. Returns -1 when
        /// the graph is full.
        /// </summary>
        public int Add(string op, List<int> args)
        {
            string key = Key(op, args);
            if (_memo.TryGetValue(key, out int known))
            {
                return Find(known);
            }
            if (Size == _maxNodes)
            {
                _full = true;
                return -1;
            }
            int node = Size;
            List<int> classes = args.Select(Find).ToList();
            _op.Add(op);
            _args.Add(classes);
            _parent.Add(node);
            _alive.Add(true);
            _shown.Add(node);
            _memo[key] = node;
            string label = classes.Count == 0 ? op : string.Join($" {op} ", classes.Select(a => $"e{a}"));
            _table.AddRow($"e{node}: {label}");
            _table.Set(node, 0, node);
            return node;
        }

        public int AddTerm(Term term) => Add(term.Op, term.Kids.Select(AddTerm).ToList());

        /// <summary>Declare two classes equal. Returns false if they already were.</summary>
        public bool Union(int a, int b)
        {
            (a, b) = (Find(a), Find(b));
            if (a == b)
            {
                return false;
            }
            _parent[Math.Max(a, b)] = Math.Min(a, b);
            for (int node = 0; node < Size; node++)
            {
                int cls = Find(node);
                if (_shown[node] != cls)
                {
                    _shown[node] = cls;
                    _table.Set(node, 0, cls);
                }
            }
            return true;
        }

        /// <summary>
        /// Restore the invariant after unions: two nodes with the same operator and equal argument
        /// classes are the same term, so their classes are merged and the later node is retired.
        /// </summary>
        public void Rebuild()
        {
            bool changed = true;
            while (changed)
            {
                changed = false;
                Dictionary<string, int> memo = new();
                for (int node = 0; node < Size; node++)
                {
                    if (!_alive[node])
                    {
                        continue;
                    }
                    string key = Key(_op[node], _args[node]);
                    if (!memo.TryGetValue(key, out int known))
                    {
                        memo[key] = node;
                        continue;
                    }
                    _alive[node] = false;
                    _table.Mark(node, 0, "rejected");
                    if (Union(known, node))
                    {
                        changed = true;
                    }
                }
                _memo = memo;
            }
        }

        /// <summary>Every way the pattern fits some term of the class, as bindings of its variables to classes.</summary>
        public List<Dictionary<string, int>> Match(Term pattern, int cls, Dictionary<string, int> bound)
        {
            cls = Find(cls);
            if (pattern.IsVariable)
            {
                if (bound.TryGetValue(pattern.Op, out int known))
                {
                    if (Find(known) != cls)
                    {
                        return [];
                    }
                    return [bound];
                }
                return [new Dictionary<string, int>(bound) { [pattern.Op] = cls }];
            }
            List<Dictionary<string, int>> found = [];
            for (int node = 0; node < Size; node++)
            {
                if (!_alive[node] || Find(node) != cls)
                {
                    continue;
                }
                if (_op[node] != pattern.Op || _args[node].Count != pattern.Kids.Count)
                {
                    continue;
                }
                List<Dictionary<string, int>> partial = [bound];
                for (int k = 0; k < pattern.Kids.Count; k++)
                {
                    List<Dictionary<string, int>> extended = [];
                    foreach (Dictionary<string, int> bindings in partial)
                    {
                        extended.AddRange(Match(pattern.Kids[k], _args[node][k], bindings));
                    }
                    partial = extended;
                }
                found.AddRange(partial);
            }
            return found;
        }

        /// <summary>Add the pattern with its variables filled in. Returns its class, or -1 if the graph is full.</summary>
        public int Instantiate(Term pattern, Dictionary<string, int> bound)
        {
            if (pattern.IsVariable)
            {
                return bound[pattern.Op];
            }
            List<int> args = [];
            foreach (Term kid in pattern.Kids)
            {
                int arg = Instantiate(kid, bound);
                if (arg == -1)
                {
                    return -1;
                }
                args.Add(arg);
            }
            return Add(pattern.Op, args);
        }

        /// <summary>
        /// Apply every rule everywhere it fits, adding the result beside what it matched instead of in
        /// its place, until a round adds nothing. Returns false if a limit stopped it first.
        /// </summary>
        public bool Saturate(List<Rule> rules, TracedGrid ruleTable, int maxIterations)
        {
            int[] merges = new int[rules.Count];
            int[] shown = Enumerable.Repeat(-1, rules.Count).ToArray();
            for (int iteration = 1; iteration <= maxIterations; iteration++)
            {
                _t.Set("iteration", iteration);
                List<(int Rule, int Class, Dictionary<string, int> Bindings)> matches = [];
                for (int r = 0; r < rules.Count; r++)
                {
                    int count = 0;
                    for (int cls = 0; cls < Size; cls++)
                    {
                        if (Find(cls) == cls)
                        {
                            foreach (Dictionary<string, int> bindings in Match(rules[r].Lhs, cls, new Dictionary<string, int>()))
                            {
                                matches.Add((r, cls, bindings));
                                count++;
                            }
                        }
                    }
                    if (count != shown[r])
                    {
                        shown[r] = count;
                        ruleTable.Set(r, 0, count);
                    }
                }
                int before = Size;
                bool merged = false;
                foreach ((int r, int cls, Dictionary<string, int> bindings) in matches) // all matches were found before anything is changed
                {
                    int result = Instantiate(rules[r].Rhs, bindings);
                    if (result == -1)
                    {
                        break;
                    }
                    if (Union(cls, result))
                    {
                        merged = true;
                        merges[r]++;
                        ruleTable.Set(r, 1, merges[r]);
                    }
                }
                Rebuild();
                _t.Set("e-nodes", Size);
                if (_full)
                {
                    return false;
                }
                if (Size == before && !merged)
                {
                    return true;
                }
            }
            return false;
        }

        /// <summary>
        /// The cheapest term of a class. The cost of a node is its operator's cost plus the cost of the
        /// cheapest term of each argument class; repeat until no class gets cheaper.
        /// </summary>
        public Term Extract(int root)
        {
            int[] best = Enumerable.Repeat(Unknown, Size).ToArray(); // by class: the cost of its cheapest term
            int[] choice = Enumerable.Repeat(-1, Size).ToArray(); // and the node at its top
            int[] nodeCost = Enumerable.Repeat(Unknown, Size).ToArray();
            bool changed = true;
            while (changed)
            {
                changed = false;
                for (int node = 0; node < Size; node++)
                {
                    if (!_alive[node])
                    {
                        continue;
                    }
                    int cost = CostOf(_op[node], _costs);
                    foreach (int arg in _args[node])
                    {
                        cost = Math.Min(Unknown, cost + best[Find(arg)]);
                    }
                    nodeCost[node] = cost;
                    int cls = Find(node);
                    if (cost < best[cls])
                    {
                        best[cls] = cost;
                        choice[cls] = node;
                        changed = true;
                    }
                }
            }
            for (int node = 0; node < Size; node++)
            {
                if (_alive[node] && nodeCost[node] < Unknown)
                {
                    _table.Set(node, 1, nodeCost[node]);
                }
            }
            return Build(Find(root), choice);
        }

        private Term Build(int cls, int[] choice)
        {
            int node = choice[cls];
            _table.Mark(node, 1, "path");
            List<Term> kids = [];
            foreach (int arg in _args[node])
            {
                kids.Add(Build(Find(arg), choice));
            }
            return new Term(_op[node], kids);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Copy of an earlier node");
        t.Legend("path", "In the cheapest term");
        Term expression = Parse(input.GetProperty("expression").GetString()!);
        List<Rule> rules = input.GetProperty("rules").EnumerateArray()
            .Select(rule => new Rule(rule.GetProperty("name").GetString()!, Parse(rule.GetProperty("lhs").GetString()!),
                Parse(rule.GetProperty("rhs").GetString()!)))
            .ToList();
        JsonElement costs = input.GetProperty("costs");
        int maxNodes = input.GetProperty("max_nodes").GetInt32();
        if (TermSize(expression) > maxNodes)
        {
            throw new ArgumentException("max_nodes is too small to hold the expression");
        }
        TracedGrid ruleTable = t.Table("rules",
            rules.Select(rule => $"{rule.Name}: {Show(rule.Lhs)} => {Show(rule.Rhs)}").ToList(), ["matches", "merges"]);
        t.Set("start cost", TermCost(expression, costs));
        Term stuck = Greedy(expression, rules, input.GetProperty("max_greedy_steps").GetInt32(), t);
        t.Set("greedy cost", TermCost(stuck, costs));

        var graph = new Graph(costs, maxNodes, t);
        int root = graph.AddTerm(expression);
        bool saturated = graph.Saturate(rules, ruleTable, input.GetProperty("max_iterations").GetInt32());
        if (saturated)
        {
            t.Note($"A whole round added nothing: the e-graph is saturated with {graph.Size} e-nodes, and holds "
                + "every form the rules can reach");
        }
        else
        {
            t.Note($"Stopped at the limit with {graph.Size} e-nodes and rules still adding more: the answer is "
                + "the best form found so far, not the best there is");
        }
        Term best = graph.Extract(root);
        t.Set("best", Show(best));
        t.Set("best cost", TermCost(best, costs));
    }
}
