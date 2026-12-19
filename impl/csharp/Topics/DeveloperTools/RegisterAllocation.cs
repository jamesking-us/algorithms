// Register allocation: work out where each temporary of a piece of straight-line code is live, then
// fit the temporaries into k registers twice, by linear scan over live intervals and by colouring the
// interference graph.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class RegisterAllocation
{
    /// <summary>The mark that stands for each register.</summary>
    private static readonly string[] RegisterStates = ["path", "tree", "pivot"];

    /// <summary>
    /// Temporaries start with a small letter. `return` is a keyword, and a name that ends with a
    /// bracket, such as `f(`, is a function.
    /// </summary>
    private static bool IsVariable(string token) =>
        token[0] >= 'a' && token[0] <= 'z' && !token.EndsWith('(') && token != "return";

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

    private static bool Has(int set, int v) => (set >> v & 1) != 0;

    /// <summary>
    /// Straight-line code over temporaries, and k registers to keep them in.
    ///
    /// Every temporary is written before it is read. A temporary ends up in a register, or in -1 if it
    /// is spilled to memory.
    /// </summary>
    public sealed class Allocator
    {
        private readonly Tracer _t;
        private readonly int _k;
        private readonly List<string> _names = [];
        private readonly List<int> _target = []; // the temporary each statement assigns, or -1
        private readonly List<List<int>> _uses = []; // the temporaries each statement reads
        private readonly int _lines;
        private readonly int _count;
        private readonly int[] _start; // first and last statement that mentions each temporary
        private readonly int[] _end;
        private readonly TracedGrid _live;
        private readonly TracedGrid _result;

        /// <summary>Bit v is set when temporary v is needed after the statement.</summary>
        public int[] LiveOut { get; }

        public Allocator(JsonElement code, int registers, Tracer t)
        {
            if (registers < 1 || registers > RegisterStates.Length)
            {
                throw new ArgumentException($"the number of registers must be from 1 to {RegisterStates.Length}");
            }
            _t = t;
            _k = registers;
            List<string> labels = [];
            foreach (JsonElement statement in code.EnumerateArray())
            {
                List<int> reads = [];
                List<string> tokens = statement.GetProperty("expr").EnumerateArray().Select(e => e.GetString()!).ToList();
                foreach (string token in tokens.Where(IsVariable))
                {
                    int v = _names.IndexOf(token);
                    if (v == -1)
                    {
                        throw new ArgumentException($"{token} is read before it is written");
                    }
                    if (!reads.Contains(v))
                    {
                        reads.Add(v);
                    }
                }
                _uses.Add(reads);
                string name = statement.TryGetProperty("def", out JsonElement def) ? def.GetString()! : "";
                if (name != "" && !_names.Contains(name))
                {
                    _names.Add(name);
                }
                _target.Add(name == "" ? -1 : _names.IndexOf(name));
                string text = Join(tokens);
                labels.Add(name == "" ? $"{labels.Count + 1}: {text}" : $"{labels.Count + 1}: {name} = {text}");
            }
            _lines = labels.Count;
            _count = _names.Count;
            LiveOut = new int[_lines];
            _start = Enumerable.Repeat(-1, _count).ToArray();
            _end = Enumerable.Repeat(-1, _count).ToArray();
            _live = t.Table("live", labels, _names);
            _result = t.Table("registers", ["linear scan", "colouring"], _names);
        }

        /// <summary>
        /// Walk the code backwards. A temporary is live after a statement if a later statement reads it
        /// before any statement writes it again.
        /// </summary>
        public void Liveness()
        {
            int live = 0;
            for (int line = _lines - 1; line >= 0; line--)
            {
                LiveOut[line] = live;
                for (int v = 0; v < _count; v++)
                {
                    if (Has(live, v))
                    {
                        _live.Mark(line, v, "done");
                    }
                }
                if (_target[line] != -1)
                {
                    live &= ~(1 << _target[line]);
                    _live.SetText(line, _target[line], "def");
                }
                foreach (int v in _uses[line])
                {
                    live |= 1 << v;
                    _live.SetText(line, v, v == _target[line] ? "both" : "use");
                }
            }
        }

        /// <summary>
        /// Each temporary's interval: from the first statement that mentions it to the last. Linear scan
        /// keeps no more than this, so it cannot see a gap in which the value is not needed. Returns the
        /// number of cells that lie in such a gap.
        /// </summary>
        public int Intervals()
        {
            for (int line = 0; line < _lines; line++)
            {
                foreach (int v in _uses[line].Append(_target[line]))
                {
                    if (v != -1)
                    {
                        if (_start[v] == -1)
                        {
                            _start[v] = line;
                        }
                        _end[v] = line;
                    }
                }
            }
            int holes = 0;
            for (int v = 0; v < _count; v++)
            {
                for (int line = _start[v]; line < _end[v]; line++)
                {
                    if (!Has(LiveOut[line], v))
                    {
                        _live.Mark(line, v, "visited");
                        holes++;
                    }
                }
            }
            return holes;
        }

        /// <summary>Write where a temporary lives into the table of results.</summary>
        private void Show(int row, int v, int register)
        {
            if (register == -1)
            {
                _result.SetText(row, v, "mem");
                _result.Mark(row, v, "target");
            }
            else
            {
                _result.SetText(row, v, $"r{register + 1}");
                _result.Mark(row, v, RegisterStates[register]);
            }
        }

        /// <summary>
        /// Take the intervals in order of their start. `active` holds the intervals that occupy a
        /// register now, in order of their end. An interval that starts when every register is taken
        /// forces a spill: of itself or of the active interval that ends last, whichever ends later.
        /// </summary>
        public int[] LinearScan()
        {
            List<int> order = Enumerable.Range(0, _count).OrderBy(v => _start[v]).ThenBy(v => v).ToList();
            int[] register = Enumerable.Repeat(-1, _count).ToArray();
            bool[] free = Enumerable.Repeat(true, _k).ToArray();
            List<int> active = [];
            foreach (int v in order)
            {
                while (active.Count > 0 && _end[active[0]] <= _start[v])
                {
                    free[register[active[0]]] = true; // its last use is here or earlier: the register is free
                    active.RemoveAt(0);
                }
                if (active.Count == _k)
                {
                    int last = active[^1];
                    if (_end[last] > _end[v])
                    {
                        _t.Note($"No register is free for {_names[v]}: {_names[last]} is needed for "
                            + $"longer, so it is spilled and {_names[v]} takes its register");
                        register[v] = register[last];
                        register[last] = -1;
                        Show(0, last, -1);
                        active.RemoveAt(active.Count - 1);
                    }
                    else
                    {
                        _t.Note($"No register is free for {_names[v]}, and no active interval ends "
                            + $"later than it does: {_names[v]} is spilled");
                    }
                }
                else
                {
                    register[v] = Array.IndexOf(free, true);
                }
                if (register[v] != -1)
                {
                    free[register[v]] = false;
                    int place = 0;
                    while (place < active.Count && _end[active[place]] <= _end[v])
                    {
                        place++;
                    }
                    active.Insert(place, v);
                }
                Show(0, v, register[v]);
                _t.Set("active", string.Join(" ", active.Select(u => _names[u])));
            }
            _t.Set("active", null);
            return register;
        }

        /// <summary>
        /// The interference graph: two temporaries are joined when one is assigned while the other is
        /// live, so they cannot share a register.
        /// </summary>
        public JsonElement Interference()
        {
            var edges = new List<int[]>();
            for (int line = 0; line < _lines; line++)
            {
                int d = _target[line];
                for (int v = 0; v < _count; v++)
                {
                    if (d != -1 && v != d && Has(LiveOut[line], v))
                    {
                        int[] edge = [Math.Min(d, v), Math.Max(d, v)];
                        if (!edges.Any(e => e[0] == edge[0] && e[1] == edge[1]))
                        {
                            edges.Add(edge);
                        }
                    }
                }
            }
            var nodes = _names.Select(name => new { label = name }).ToList();
            return JsonSerializer.SerializeToElement(new { directed = false, nodes, edges });
        }

        /// <summary>
        /// Simplify: keep removing a temporary with fewer than k neighbours left, since whatever its
        /// neighbours get, a register will remain for it. If none is left, remove the one with the most
        /// neighbours and hope. Select: put them back in reverse order, each in the lowest register that
        /// none of its neighbours has; one that finds none is spilled.
        /// </summary>
        public int[] Colour(TracedGraph graph)
        {
            List<int>[] neighbours = new List<int>[_count];
            for (int v = 0; v < _count; v++)
            {
                neighbours[v] = [];
            }
            foreach ((int u, int v, _) in graph.Edges)
            {
                neighbours[u].Add(v);
                neighbours[v].Add(u);
            }
            int[] degree = new int[_count];
            for (int v = 0; v < _count; v++)
            {
                degree[v] = neighbours[v].Count;
                graph.SetValue(v, degree[v]);
            }
            bool[] removed = new bool[_count];
            TracedStack stack = _t.Stack("stack", "interference");
            for (int round = 0; round < _count; round++)
            {
                int pick = -1;
                for (int v = 0; v < _count; v++)
                {
                    if (!removed[v] && degree[v] < _k)
                    {
                        pick = v;
                        break;
                    }
                }
                if (pick == -1)
                {
                    for (int v = 0; v < _count; v++)
                    {
                        if (!removed[v] && (pick == -1 || degree[v] > degree[pick]))
                        {
                            pick = v;
                        }
                    }
                    graph.MarkNode(pick, "frontier");
                    _t.Note("Every temporary left has as many neighbours as there are registers, or more: "
                        + $"{_names[pick]} has the most, so it is removed in the hope that a register is left for it");
                }
                removed[pick] = true;
                stack.Push(pick);
                graph.MarkNode(pick, "rejected");
                foreach (int u in neighbours[pick])
                {
                    if (!removed[u])
                    {
                        degree[u]--;
                        graph.SetValue(u, degree[u]);
                    }
                }
            }
            int[] register = Enumerable.Repeat(-1, _count).ToArray();
            while (!stack.IsEmpty)
            {
                int v = stack.Pop();
                bool[] taken = new bool[_k];
                foreach (int u in graph.Neighbors(v))
                {
                    if (!removed[u] && register[u] != -1)
                    {
                        taken[register[u]] = true;
                    }
                }
                removed[v] = false;
                if (taken.Contains(false))
                {
                    register[v] = Array.IndexOf(taken, false);
                    graph.MarkNode(v, RegisterStates[register[v]]);
                }
                else
                {
                    graph.MarkNode(v, "target");
                    _t.Note($"No register is left for {_names[v]}: its neighbours hold every one, so it is spilled");
                }
                Show(1, v, register[v]);
            }
            return register;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int k = input.GetProperty("registers").GetInt32();
        t.Legend("done", "Live after this line");
        t.Legend("visited", "In the interval, not live");
        t.Legend("rejected", "Removed from the graph");
        t.Legend("frontier", "May have to be spilled");
        t.Legend("target", "Spilled to memory");
        for (int r = 0; r < Math.Min(k, RegisterStates.Length); r++)
        {
            t.Legend(RegisterStates[r], $"In register r{r + 1}");
        }
        t.Set("registers", k);
        var allocator = new Allocator(input.GetProperty("code"), k, t);
        allocator.Liveness();
        int holes = allocator.Intervals();
        if (holes > 0)
        {
            t.Note("Some intervals have gaps in which the value is not needed. Linear scan keeps the register "
                + "through the gap; the interference graph does not join temporaries across it");
        }
        int[] scan = allocator.LinearScan();
        TracedGraph graph = t.Graph("interference", allocator.Interference());
        int[] coloured = allocator.Colour(graph);
        t.Set("spilled by linear scan", scan.Count(r => r == -1));
        t.Set("spilled by colouring", coloured.Count(r => r == -1));
    }
}
