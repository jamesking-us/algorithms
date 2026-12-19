// Abstract interpretation with intervals: run a program on ranges of values instead of values, joining
// ranges where paths meet and widening at loop headers so that the run ends, then narrow once, and use
// the ranges to prove that an array index stays in bounds.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class AbstractInterpretation
{
    /// <summary>A bound this large stands for infinity.</summary>
    public const int Inf = 1_000_000_000;

    /// <summary>A bound as text.</summary>
    private static string Bound(int value) => value >= Inf ? "∞" : value <= -Inf ? "-∞" : value.ToString();

    private static string Interval(int lo, int hi) => $"[{Bound(lo)}, {Bound(hi)}]";

    private static int Clamp(long value) => (int)Math.Max(-Inf, Math.Min(Inf, value));

    /// <summary>The smallest state that covers both. A state holds lo and hi for each variable in turn.</summary>
    public static int[] Join(int[] a, int[] b)
    {
        int[] result = new int[a.Length];
        for (int k = 0; k < a.Length; k += 2)
        {
            result[k] = Math.Min(a[k], b[k]);
            result[k + 1] = Math.Max(a[k + 1], b[k + 1]);
        }
        return result;
    }

    /// <summary>A bound that has moved since last time is not followed step by step: it jumps to infinity.</summary>
    public static int[] Widen(int[] old, int[] now)
    {
        int[] result = new int[old.Length];
        for (int k = 0; k < old.Length; k += 2)
        {
            result[k] = now[k] >= old[k] ? old[k] : -Inf;
            result[k + 1] = now[k + 1] <= old[k + 1] ? old[k + 1] : Inf;
        }
        return result;
    }

    /// <summary>Take back what widening gave away: an infinite bound is replaced by the recomputed one.</summary>
    public static int[] Narrow(int[] old, int[] now)
    {
        int[] result = new int[old.Length];
        for (int k = 0; k < old.Length; k += 2)
        {
            result[k] = old[k] == -Inf ? now[k] : old[k];
            result[k + 1] = old[k + 1] == Inf ? now[k + 1] : old[k + 1];
        }
        return result;
    }

    /// <summary>
    /// An assignment `Target = Tokens`, where the tokens are one operand or `operand + operand` or
    /// `operand - operand`, or an access a[Target] to the array.
    /// </summary>
    private sealed record Statement(bool Access, string Target, List<string> Tokens);

    /// <summary>A condition `Variable Comparison Constant` on an edge.</summary>
    private sealed record Guard(string Variable, string Comparison, int Constant);

    /// <summary>
    /// A control-flow graph whose block 0 is the entry, the statements of each block and a guard on
    /// each edge. Into[b] is the state on entry to block b, or null while no path is known to reach it.
    /// </summary>
    public sealed class IntervalAnalysis
    {
        private readonly TracedGraph _graph;
        private readonly Tracer _t;
        private readonly int _n;
        private readonly List<List<Statement>> _blocks = [];
        private readonly List<Guard?> _guards = []; // null for an edge that is always taken
        private readonly List<(int U, int V)> _edges = [];
        private readonly List<string> _variables = [];
        private readonly int _length;
        private readonly int _maxVisits;
        private readonly bool[] _widenAt; // the blocks an edge leads back to: every loop passes through one
        private readonly int[] _entryRow;
        private readonly TracedGrid _table;
        private readonly int?[][] _shown;

        public bool Widening { get; }
        public int Visits { get; private set; }
        public int[]?[] Into { get; }

        public IntervalAnalysis(TracedGraph graph, JsonElement input, Tracer t)
        {
            _graph = graph;
            _t = t;
            _n = graph.Size;
            _length = input.GetProperty("length").GetInt32();
            Widening = input.GetProperty("widening").GetBoolean();
            _maxVisits = input.GetProperty("max_visits").GetInt32();
            foreach (JsonElement block in input.GetProperty("blocks").EnumerateArray())
            {
                List<Statement> statements = [];
                foreach (JsonElement item in block.EnumerateArray())
                {
                    bool access = !item.TryGetProperty("def", out JsonElement target);
                    string name = access ? item.GetProperty("index").GetString()! : target.GetString()!;
                    List<string> tokens = access
                        ? []
                        : item.GetProperty("expr").EnumerateArray().Select(e => e.GetString()!).ToList();
                    foreach (string token in tokens.Where(token => token[0] >= 'a' && token[0] <= 'z').Prepend(name))
                    {
                        Remember(token);
                    }
                    statements.Add(new Statement(access, name, tokens));
                }
                _blocks.Add(statements);
            }
            foreach (JsonElement item in input.GetProperty("guards").EnumerateArray())
            {
                Guard? guard = item.GetArrayLength() == 0
                    ? null
                    : new Guard(item[0].GetString()!, item[1].GetString()!, item[2].GetInt32());
                if (guard is not null)
                {
                    Remember(guard.Variable);
                }
                _guards.Add(guard);
            }
            _widenAt = new bool[_n];
            foreach ((int u, int v, _) in graph.Edges)
            {
                Guard? guard = _guards[_edges.Count];
                _edges.Add((u, v));
                if (u >= v)
                {
                    _widenAt[v] = true;
                }
                if (guard is not null)
                {
                    graph.LabelEdge(u, v, $"{guard.Variable} {guard.Comparison} {guard.Constant}");
                }
            }
            _entryRow = new int[_n];
            List<string> labels = [];
            for (int b = 0; b < _n; b++)
            {
                _entryRow[b] = labels.Count;
                labels.Add($"{graph.Label(b)} entry");
                foreach (Statement statement in _blocks[b])
                {
                    labels.Add(statement.Access
                        ? $"a[{statement.Target}] = 0"
                        : $"{statement.Target} = {string.Join(" ", statement.Tokens)}");
                }
            }
            List<string> columns = [];
            foreach (string name in _variables)
            {
                columns.Add($"{name} min");
                columns.Add($"{name} max");
            }
            _table = t.Table("ranges", labels, columns);
            _shown = labels.Select(_ => new int?[columns.Count]).ToArray();
            Into = new int[]?[_n];
        }

        private void Remember(string name)
        {
            if (!_variables.Contains(name))
            {
                _variables.Add(name);
            }
        }

        /// <summary>Write the range of variable v into a row of the table, if it is not there already.</summary>
        private void Show(int row, int v, int[] state)
        {
            for (int c = 2 * v; c <= 2 * v + 1; c++)
            {
                if (_shown[row][c] != state[c])
                {
                    _shown[row][c] = state[c];
                    if (-Inf < state[c] && state[c] < Inf)
                    {
                        _table.Set(row, c, state[c]);
                    }
                    else
                    {
                        _table.SetText(row, c, Bound(state[c]));
                    }
                }
            }
        }

        private void ShowEntry(int b)
        {
            for (int v = 0; v < _variables.Count; v++)
            {
                Show(_entryRow[b], v, Into[b]!);
            }
        }

        /// <summary>The range of a variable, or the single value of a constant.</summary>
        private (int Lo, int Hi) Operand(string token, int[] state)
        {
            int v = _variables.IndexOf(token);
            return v >= 0 ? (state[2 * v], state[2 * v + 1]) : (int.Parse(token), int.Parse(token));
        }

        /// <summary>The range of `operand`, `operand + operand` or `operand - operand`.</summary>
        private (int Lo, int Hi) Evaluate(List<string> tokens, int[] state)
        {
            (int lo, int hi) = Operand(tokens[0], state);
            if (tokens.Count == 1)
            {
                return (lo, hi);
            }
            (int otherLo, int otherHi) = Operand(tokens[2], state);
            if (tokens[1] == "-")
            {
                (otherLo, otherHi) = (-otherHi, -otherLo);
            }
            else if (tokens[1] != "+")
            {
                throw new ArgumentException($"unknown operator {tokens[1]}");
            }
            lo = lo == -Inf || otherLo == -Inf ? -Inf : Clamp((long)lo + otherLo);
            hi = hi == Inf || otherHi == Inf ? Inf : Clamp((long)hi + otherHi);
            return (lo, hi);
        }

        /// <summary>The state at the end of block b, given the state at its start.</summary>
        private int[] Transfer(int b, int[] start, bool visible)
        {
            int[] state = (int[])start.Clone();
            for (int k = 0; k < _blocks[b].Count; k++)
            {
                Statement statement = _blocks[b][k];
                int v = _variables.IndexOf(statement.Target);
                if (!statement.Access)
                {
                    (state[2 * v], state[2 * v + 1]) = Evaluate(statement.Tokens, state);
                }
                if (visible)
                {
                    Show(_entryRow[b] + 1 + k, v, state);
                }
            }
            return state;
        }

        /// <summary>The part of a state in which a guard holds, or null if it holds nowhere in it.</summary>
        private int[]? Refine(int[] state, Guard? guard)
        {
            if (guard is null)
            {
                return state;
            }
            int v = _variables.IndexOf(guard.Variable);
            int lo = state[2 * v];
            int hi = state[2 * v + 1];
            switch (guard.Comparison)
            {
                case "<":
                    hi = Math.Min(hi, guard.Constant - 1);
                    break;
                case "<=":
                    hi = Math.Min(hi, guard.Constant);
                    break;
                case ">":
                    lo = Math.Max(lo, guard.Constant + 1);
                    break;
                case ">=":
                    lo = Math.Max(lo, guard.Constant);
                    break;
                default:
                    throw new ArgumentException($"unknown comparison {guard.Comparison}");
            }
            if (lo > hi)
            {
                return null;
            }
            int[] refined = (int[])state.Clone();
            (refined[2 * v], refined[2 * v + 1]) = (lo, hi);
            return refined;
        }

        /// <summary>
        /// Push states along the edges until none changes. Returns false if that took more than the
        /// allowed number of block visits, in which case the states are not yet safe to use.
        /// </summary>
        public bool Analyse()
        {
            int[] top = new int[2 * _variables.Count]; // nothing is known about any variable on entry
            for (int v = 0; v < _variables.Count; v++)
            {
                (top[2 * v], top[2 * v + 1]) = (-Inf, Inf);
            }
            Into[0] = top;
            ShowEntry(0);
            TracedQueue worklist = _t.Queue("worklist", "cfg");
            bool[] queued = new bool[_n];
            worklist.Push(0);
            queued[0] = true;
            while (!worklist.IsEmpty)
            {
                if (Visits == _maxVisits)
                {
                    return false;
                }
                int b = worklist.Pop();
                queued[b] = false;
                Visits++;
                _t.Set("block visits", Visits);
                _graph.MarkNode(b, "active");
                int[] leaving = Transfer(b, Into[b]!, true);
                for (int k = 0; k < _edges.Count; k++)
                {
                    if (_edges[k].U != b)
                    {
                        continue;
                    }
                    int s = _edges[k].V;
                    int[]? arriving = Refine(leaving, _guards[k]);
                    if (arriving is null)
                    {
                        continue; // the guard cannot hold: nothing flows along this edge
                    }
                    int[]? before = Into[s];
                    int[] merged = before is null ? arriving : Join(before, arriving);
                    if (Widening && _widenAt[s] && before is not null)
                    {
                        int[] widened = Widen(before, merged);
                        if (!widened.SequenceEqual(merged))
                        {
                            _t.Note($"{Describe(before, merged)} at the loop header {_graph.Label(s)}: "
                                + "widening sends the moving bound to infinity instead of following it");
                        }
                        merged = widened;
                    }
                    if (before is null || !merged.SequenceEqual(before))
                    {
                        Into[s] = merged;
                        ShowEntry(s);
                        if (!queued[s])
                        {
                            queued[s] = true;
                            worklist.Push(s);
                        }
                    }
                }
                _graph.MarkNode(b, "visited");
            }
            return true;
        }

        /// <summary>The first variable whose range differs between two states, in words.</summary>
        private string Describe(int[] old, int[] now)
        {
            for (int v = 0; v < _variables.Count; v++)
            {
                if (old[2 * v] != now[2 * v] || old[2 * v + 1] != now[2 * v + 1])
                {
                    return $"{_variables[v]} grew from {Interval(old[2 * v], old[2 * v + 1])} to "
                        + Interval(now[2 * v], now[2 * v + 1]);
                }
            }
            return "nothing changed";
        }

        /// <summary>
        /// Recompute the entry state of every block once from its predecessors, in block order, and let
        /// the result replace infinite bounds. Returns how many blocks improved.
        /// </summary>
        public int NarrowingPass()
        {
            int improved = 0;
            for (int b = 1; b < _n; b++)
            {
                int[]? before = Into[b];
                if (before is null)
                {
                    continue;
                }
                int[]? recomputed = null;
                for (int k = 0; k < _edges.Count; k++)
                {
                    (int p, int s) = _edges[k];
                    if (s == b && Into[p] is int[] source)
                    {
                        int[]? arriving = Refine(Transfer(p, source, false), _guards[k]);
                        if (arriving is not null)
                        {
                            recomputed = recomputed is null ? arriving : Join(recomputed, arriving);
                        }
                    }
                }
                if (recomputed is null)
                {
                    continue;
                }
                int[] narrowed = Narrow(before, recomputed);
                if (!narrowed.SequenceEqual(before))
                {
                    improved++;
                    _graph.MarkNode(b, "active");
                    Into[b] = narrowed;
                    ShowEntry(b);
                    _graph.MarkNode(b, "visited");
                }
            }
            for (int b = 0; b < _n; b++)
            {
                if (Into[b] is int[] state)
                {
                    Transfer(b, state, true);
                }
            }
            return improved;
        }

        /// <summary>
        /// Decide every array access: "safe" if the whole range of the index is inside the array,
        /// "alarm" if some of it is outside, "unreached" if no path gets to the access.
        /// </summary>
        public List<string> Check()
        {
            List<string> verdicts = [];
            for (int b = 0; b < _n; b++)
            {
                int[]? state = (int[]?)Into[b]?.Clone();
                for (int k = 0; k < _blocks[b].Count; k++)
                {
                    Statement statement = _blocks[b][k];
                    int row = _entryRow[b] + 1 + k;
                    if (state is null)
                    {
                        if (statement.Access)
                        {
                            verdicts.Add("unreached");
                        }
                        continue;
                    }
                    int v = _variables.IndexOf(statement.Target);
                    if (!statement.Access)
                    {
                        (state[2 * v], state[2 * v + 1]) = Evaluate(statement.Tokens, state);
                        continue;
                    }
                    bool safe = state[2 * v] >= 0 && state[2 * v + 1] <= _length - 1;
                    verdicts.Add(safe ? "safe" : "alarm");
                    _table.Mark(row, 2 * v, safe ? "done" : "target");
                    _table.Mark(row, 2 * v + 1, safe ? "done" : "target");
                    if (!safe)
                    {
                        _t.Note($"a[{statement.Target}] in {_graph.Label(b)}: {statement.Target} may be "
                            + $"anywhere in {Interval(state[2 * v], state[2 * v + 1])}, and the array has "
                            + $"elements 0 to {_length - 1}");
                    }
                }
            }
            return verdicts;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Index proved in bounds");
        t.Legend("target", "Index may be out of bounds");
        t.Set("array length", input.GetProperty("length").GetInt32());
        TracedGraph graph = t.Graph("cfg", input.GetProperty("cfg"));
        var analysis = new IntervalAnalysis(graph, input, t);
        if (!analysis.Analyse())
        {
            t.Note($"Gave up after {analysis.Visits} block visits with the ranges still growing: nothing is proved. "
                + "Without widening the analysis needs as many rounds as the loop itself");
            return;
        }
        if (!analysis.Widening)
        {
            List<string> found = analysis.Check();
            t.Note($"The ranges stopped changing after {analysis.Visits} block visits, with no widening and so "
                + $"nothing to narrow. Accesses proved in bounds: {found.Count(v => v == "safe")} of {found.Count}");
            return;
        }
        List<string> first = analysis.Check();
        if (first.Contains("alarm"))
        {
            t.Note("Widening may have thrown away more than it had to: one narrowing pass, then the check again");
        }
        else
        {
            t.Note("Every access is proved already. One narrowing pass tightens the infinite bounds all the same");
        }
        analysis.NarrowingPass();
        List<string> verdicts = analysis.Check();
        t.Note($"After {analysis.Visits} block visits and one narrowing pass: {verdicts.Count(v => v == "safe")} of "
            + $"{verdicts.Count} accesses proved in bounds, {verdicts.Count(v => v == "alarm")} reported");
    }
}
