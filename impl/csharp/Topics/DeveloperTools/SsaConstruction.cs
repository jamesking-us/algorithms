// SSA construction: find which block dominates which, place a phi function wherever two definitions of
// a variable can meet, and rename so that every name is assigned exactly once.
using System.Numerics;
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class SsaConstruction
{
    /// <summary>
    /// Variables start with a small letter. `if` and `return` are keywords, and a name that ends with a
    /// bracket, such as `f(`, is a function.
    /// </summary>
    private static bool IsVariable(string token) =>
        token[0] >= 'a' && token[0] <= 'z' && !token.EndsWith('(') && token != "if" && token != "return";

    /// <summary>Tokens as source text: spaces between them, except inside the brackets of a call.</summary>
    private static string Join(IReadOnlyList<string> tokens)
    {
        string text = "";
        for (int k = 0; k < tokens.Count; k++)
        {
            if (k > 0 && !tokens[k - 1].EndsWith('(') && tokens[k] != ")" && tokens[k] != ",")
            {
                text += " ";
            }
            text += tokens[k];
        }
        return text;
    }

    /// <summary>An assignment (Target is not empty), a branch or a return.</summary>
    private sealed record Statement(string Target, List<string> Tokens);

    /// <summary>A phi function at the top of a block: one argument for each predecessor of the block.</summary>
    public sealed class Phi(int variable, int arguments)
    {
        public int Variable { get; } = variable;
        public string Target { get; set; } = "";
        public string[] Arguments { get; } = Enumerable.Repeat("", arguments).ToArray();
        /// <summary>Its row in the table of code.</summary>
        public int Row { get; set; } = -1;
    }

    /// <summary>
    /// A control-flow graph whose block 0 is the entry, and the statements of each block.
    ///
    /// A set of blocks is one integer with bit b set when block b is in it.
    /// </summary>
    public sealed class SsaBuilder
    {
        private readonly TracedGraph _graph;
        private readonly Tracer _t;
        private readonly int _n;
        private readonly List<int>[] _successors;
        private readonly List<int>[] _predecessors;
        private readonly List<Statement>[] _blocks;
        private readonly List<string> _variables = []; // in order of first appearance
        private readonly int[] _firstRow; // the row of each block's first statement in the table of code
        private readonly TracedGrid _code;
        private readonly int[] _counter;
        private readonly List<int>[] _stack;

        public int[] Dom { get; }
        public int[] Idom { get; }
        public int[] Frontier { get; }
        public List<Phi>[] Phis { get; }
        /// <summary>The statements of each block in SSA form.</summary>
        public List<string>[] Renamed { get; }

        public SsaBuilder(TracedGraph graph, JsonElement blocks, Tracer t)
        {
            _graph = graph;
            _t = t;
            _n = graph.Size;
            _successors = new List<int>[_n];
            _predecessors = new List<int>[_n];
            _blocks = new List<Statement>[_n];
            Phis = new List<Phi>[_n];
            Renamed = new List<string>[_n];
            for (int b = 0; b < _n; b++)
            {
                _successors[b] = [];
                _predecessors[b] = [];
                _blocks[b] = [];
                Phis[b] = [];
                Renamed[b] = [];
            }
            foreach ((int u, int v, _) in graph.Edges)
            {
                _successors[u].Add(v);
                _predecessors[v].Add(u);
            }
            if (_predecessors[0].Count > 0)
            {
                throw new ArgumentException("the entry block must have no predecessor");
            }
            bool[] seen = new bool[_n];
            seen[0] = true;
            Stack<int> stack = new([0]);
            while (stack.Count > 0)
            {
                int u = stack.Pop();
                foreach (int v in _successors[u])
                {
                    if (!seen[v])
                    {
                        seen[v] = true;
                        stack.Push(v);
                    }
                }
            }
            if (seen.Contains(false))
            {
                throw new ArgumentException("every block must be reachable from the entry");
            }
            _firstRow = new int[_n];
            List<string> labels = [];
            int widest = 1; // the most names one statement reads, or one phi merges
            for (int b = 0; b < _n; b++)
            {
                _firstRow[b] = labels.Count;
                widest = Math.Max(widest, _predecessors[b].Count);
                foreach (JsonElement item in blocks[b].EnumerateArray())
                {
                    string target = item.TryGetProperty("def", out JsonElement def) ? def.GetString()! : "";
                    List<string> tokens = item.GetProperty("expr").EnumerateArray().Select(e => e.GetString()!).ToList();
                    List<string> reads = tokens.Where(IsVariable).ToList();
                    widest = Math.Max(widest, reads.Count);
                    foreach (string name in reads.Prepend(target))
                    {
                        if (name != "" && !_variables.Contains(name))
                        {
                            _variables.Add(name);
                        }
                    }
                    string text = target == "" ? Join(tokens) : $"{target} = {Join(tokens)}";
                    labels.Add($"{graph.Label(b)}: {text}");
                    _blocks[b].Add(new Statement(target, tokens));
                }
            }
            List<string> columns = ["defines"];
            for (int k = 0; k < widest; k++)
            {
                columns.Add($"arg {k + 1}");
            }
            _code = t.Table("code", labels, columns);
            Dom = new int[_n];
            Idom = Enumerable.Repeat(-1, _n).ToArray();
            Frontier = new int[_n];
            _counter = new int[_variables.Count];
            _stack = new List<int>[_variables.Count];
            for (int v = 0; v < _variables.Count; v++)
            {
                _stack[v] = [0]; // version 0 is the value a variable has on entry
            }
        }

        private static bool Has(int set, int b) => (set >> b & 1) != 0;

        /// <summary>The labels of a set of blocks.</summary>
        private string Names(int blocks) =>
            string.Join(" ", Enumerable.Range(0, _n).Where(b => Has(blocks, b)).Select(_graph.Label));

        /// <summary>
        /// Dom[b], the blocks that are on every path from the entry to b. Returns the number of passes.
        ///
        /// The entry is dominated only by itself. Every other block starts with all blocks and is cut down
        /// to itself plus what all its predecessors agree on, until a whole pass changes nothing.
        /// </summary>
        public int Dominators()
        {
            int everything = (1 << _n) - 1;
            for (int b = 0; b < _n; b++)
            {
                Dom[b] = b == 0 ? 1 : everything;
                _t.Set($"dom {_graph.Label(b)}", Names(Dom[b]));
            }
            int passes = 0;
            bool changed = true;
            while (changed)
            {
                changed = false;
                passes++;
                _t.Set("pass", passes);
                for (int b = 1; b < _n; b++)
                {
                    _graph.MarkNode(b, "active");
                    int agreed = everything;
                    foreach (int p in _predecessors[b])
                    {
                        _graph.Inspect(p, b);
                        agreed &= Dom[p];
                    }
                    agreed |= 1 << b;
                    if (agreed != Dom[b])
                    {
                        Dom[b] = agreed;
                        _t.Set($"dom {_graph.Label(b)}", Names(agreed));
                        changed = true;
                    }
                    _graph.MarkNode(b, "idle");
                }
            }
            _t.Set("pass", null);
            return passes;
        }

        /// <summary>
        /// Idom[b], the closest block that dominates b and is not b. These links form a tree with the
        /// entry at its root.
        ///
        /// The dominators of a block lie on one chain from the entry, so the closest is the one with the
        /// most dominators of its own.
        /// </summary>
        public void ImmediateDominators()
        {
            for (int b = 1; b < _n; b++)
            {
                int best = -1;
                for (int d = 0; d < _n; d++)
                {
                    if (d != b && Has(Dom[b], d))
                    {
                        if (best == -1 || BitOperations.PopCount((uint)Dom[d]) > BitOperations.PopCount((uint)Dom[best]))
                        {
                            best = d;
                        }
                    }
                }
                Idom[b] = best;
            }
            for (int b = 0; b < _n; b++)
            {
                _t.Set($"dom {_graph.Label(b)}", null);
            }
            for (int b = 1; b < _n; b++)
            {
                _t.Set($"idom {_graph.Label(b)}", _graph.Label(Idom[b]));
            }
        }

        /// <summary>
        /// Frontier[b]: the blocks where b's dominance ends. Such a block has a predecessor that b
        /// dominates, but b does not strictly dominate the block itself.
        ///
        /// For each block with several predecessors, climb the idom links from each predecessor and
        /// stop at the block's own immediate dominator: every block passed has it in its frontier.
        /// </summary>
        public void Frontiers()
        {
            for (int b = 0; b < _n; b++)
            {
                if (_predecessors[b].Count < 2)
                {
                    continue;
                }
                foreach (int p in _predecessors[b])
                {
                    _graph.Inspect(p, b);
                    int runner = p;
                    while (runner != Idom[b])
                    {
                        if (!Has(Frontier[runner], b))
                        {
                            Frontier[runner] |= 1 << b;
                            _t.Set($"DF {_graph.Label(runner)}", Names(Frontier[runner]));
                        }
                        runner = Idom[runner];
                    }
                }
            }
        }

        /// <summary>
        /// Give a variable a phi at every block in the dominance frontier of a block that assigns it.
        /// The phi is itself an assignment, so its block's frontier counts too. Returns the number placed.
        /// </summary>
        public int PlacePhis()
        {
            int placed = 0;
            for (int v = 0; v < _variables.Count; v++)
            {
                string name = _variables[v];
                Queue<int> work = new(Enumerable.Range(0, _n).Where(b => _blocks[b].Any(s => s.Target == name)));
                if (work.Count == 0)
                {
                    continue;
                }
                _t.Set("variable", name);
                bool[] queued = new bool[_n];
                foreach (int b in work)
                {
                    queued[b] = true;
                    _graph.MarkNode(b, "done");
                }
                bool[] hasPhi = new bool[_n];
                int found = 0;
                while (work.Count > 0)
                {
                    int b = work.Dequeue();
                    for (int d = 0; d < _n; d++)
                    {
                        if (Has(Frontier[b], d) && !hasPhi[d])
                        {
                            hasPhi[d] = true;
                            Phi phi = new(v, _predecessors[d].Count);
                            Phis[d].Add(phi);
                            found++;
                            _graph.MarkNode(d, "target");
                            phi.Row = _code.AddRow($"{_graph.Label(d)}: {name} = phi");
                            _code.Mark(phi.Row, 0, "target");
                            _t.Note($"Phi for {name} at {_graph.Label(d)}: it is in the dominance frontier of "
                                + $"{_graph.Label(b)}, which assigns {name}");
                            if (!queued[d])
                            {
                                queued[d] = true;
                                work.Enqueue(d);
                            }
                        }
                    }
                }
                if (found == 0)
                {
                    _t.Note($"No phi for {name}: the blocks that assign it have empty dominance frontiers");
                }
                for (int b = 0; b < _n; b++)
                {
                    if (queued[b])
                    {
                        _graph.MarkNode(b, "idle");
                    }
                }
                placed += found;
            }
            _t.Set("variable", null);
            return placed;
        }

        /// <summary>The name that variable v goes by at this point of the walk.</summary>
        private string Current(int v) => $"{_variables[v]}{_stack[v][^1]}";

        /// <summary>A new name for variable v, which is from now on the current one.</summary>
        private string Fresh(int v)
        {
            _counter[v]++;
            _stack[v].Add(_counter[v]);
            return Current(v);
        }

        /// <summary>
        /// Rename block b, tell the phis of its successors which name arrives from b, rename the blocks
        /// b immediately dominates, and then forget the names b introduced. Called on the entry, this
        /// walks the whole dominator tree.
        /// </summary>
        public void Rename(int b)
        {
            _graph.MarkNode(b, "active");
            List<int> pushed = [];
            foreach (Phi phi in Phis[b])
            {
                phi.Target = Fresh(phi.Variable);
                pushed.Add(phi.Variable);
                _code.SetText(phi.Row, 0, phi.Target);
            }
            for (int k = 0; k < _blocks[b].Count; k++)
            {
                Statement statement = _blocks[b][k];
                int row = _firstRow[b] + k;
                List<string> tokens = [];
                int reads = 0;
                foreach (string token in statement.Tokens)
                {
                    if (IsVariable(token))
                    {
                        tokens.Add(Current(_variables.IndexOf(token)));
                        reads++;
                        _code.SetText(row, reads, tokens[^1]);
                    }
                    else
                    {
                        tokens.Add(token);
                    }
                }
                string text = Join(tokens);
                if (statement.Target != "")
                {
                    int v = _variables.IndexOf(statement.Target);
                    string name = Fresh(v);
                    pushed.Add(v);
                    _code.SetText(row, 0, name);
                    text = $"{name} = {text}";
                }
                Renamed[b].Add(text);
                _t.Set("in SSA form", text);
            }
            foreach (int s in _successors[b])
            {
                int position = _predecessors[s].IndexOf(b);
                if (Phis[s].Count > 0)
                {
                    _graph.Inspect(b, s);
                }
                foreach (Phi phi in Phis[s])
                {
                    phi.Arguments[position] = Current(phi.Variable);
                    _code.SetText(phi.Row, 1 + position, phi.Arguments[position]);
                }
            }
            for (int child = 1; child < _n; child++)
            {
                if (Idom[child] == b)
                {
                    Rename(child);
                }
            }
            for (int k = pushed.Count - 1; k >= 0; k--)
            {
                _stack[pushed[k]].RemoveAt(_stack[pushed[k]].Count - 1);
            }
            _graph.MarkNode(b, "visited");
        }

        /// <summary>Run every step. Returns the number of phi functions placed.</summary>
        public int Build()
        {
            Dominators();
            ImmediateDominators();
            Frontiers();
            int placed = PlacePhis();
            Rename(0);
            _t.Set("in SSA form", null);
            return placed;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Assigns the variable");
        t.Legend("target", "Gets a phi");
        t.Legend("visited", "Renamed");
        t.Legend("active", "Being renamed");
        TracedGraph graph = t.Graph("cfg", input.GetProperty("cfg"));
        var builder = new SsaBuilder(graph, input.GetProperty("blocks"), t);
        int placed = builder.Build();
        if (placed == 0)
        {
            t.Note("No two definitions of a variable ever meet, so no phi was needed: every name is assigned once");
        }
        else
        {
            t.Note($"{placed} phi function{(placed == 1 ? "" : "s")} placed: every name is now assigned exactly once");
        }
    }
}
