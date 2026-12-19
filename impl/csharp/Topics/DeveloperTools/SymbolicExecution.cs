// Symbolic execution: run a function on unknown inputs, fork at every branch that depends on them,
// carry the condition each path needs, drop paths whose condition nothing satisfies, and solve the
// condition of a path that reaches a failure to get an input that triggers it.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class SymbolicExecution
{
    private static string Negated(string comparison) => comparison switch
    {
        "<" => ">=",
        ">=" => "<",
        ">" => "<=",
        "<=" => ">",
        "==" => "!=",
        "!=" => "==",
        _ => throw new ArgumentException($"unknown comparison {comparison}"),
    };

    private static bool Holds(long left, string comparison, long right) => comparison switch
    {
        "<" => left < right,
        "<=" => left <= right,
        ">" => left > right,
        ">=" => left >= right,
        "==" => left == right,
        "!=" => left != right,
        _ => throw new ArgumentException($"unknown comparison {comparison}"),
    };

    private static List<string> Strings(JsonElement items) => items.EnumerateArray().Select(e => e.GetString()!).ToList();

    /// <summary>
    /// One statement of the function, and the row of the table of code it is shown in.
    ///
    /// Kind is "def" (target = expr), "if" (condition, then, otherwise), "while" (condition, then) or
    /// "fail". An expression is one operand or `operand op operand` with op one of + - *; a condition
    /// is `operand comparison operand`.
    /// </summary>
    private sealed class Statement(string kind, int row)
    {
        public string Kind { get; } = kind;
        public int Row { get; } = row;
        public string Target { get; set; } = "";
        public List<string> Tokens { get; set; } = [];
        public List<Statement> Then { get; set; } = [];
        public List<Statement> Otherwise { get; set; } = [];
    }

    /// <summary>
    /// Turn the statements of the input into Statement objects, adding a line of code for each. A line
    /// starts with one dot for each block it is nested in.
    /// </summary>
    private static List<Statement> Parse(JsonElement source, int depth, List<string> labels)
    {
        string indent = string.Concat(Enumerable.Repeat("· ", depth));
        List<Statement> result = [];
        foreach (JsonElement item in source.EnumerateArray())
        {
            Statement statement;
            if (item.TryGetProperty("def", out JsonElement target))
            {
                statement = new Statement("def", labels.Count) { Target = target.GetString()!, Tokens = Strings(item.GetProperty("expr")) };
                labels.Add($"{indent}{statement.Target} = {string.Join(" ", statement.Tokens)}");
            }
            else if (item.TryGetProperty("if", out JsonElement condition))
            {
                statement = new Statement("if", labels.Count) { Tokens = Strings(condition) };
                labels.Add($"{indent}if {string.Join(" ", statement.Tokens)}:");
                statement.Then = Parse(item.GetProperty("then"), depth + 1, labels);
                if (item.TryGetProperty("else", out JsonElement otherwise) && otherwise.GetArrayLength() > 0)
                {
                    labels.Add($"{indent}else:");
                    statement.Otherwise = Parse(otherwise, depth + 1, labels);
                }
            }
            else if (item.TryGetProperty("while", out JsonElement test))
            {
                statement = new Statement("while", labels.Count) { Tokens = Strings(test) };
                labels.Add($"{indent}while {string.Join(" ", statement.Tokens)}:");
                statement.Then = Parse(item.GetProperty("do"), depth + 1, labels);
            }
            else
            {
                statement = new Statement("fail", labels.Count);
                labels.Add($"{indent}fail()");
            }
            result.Add(statement);
        }
        return result;
    }

    /// <summary>
    /// `Left Comparison Right`, where each side is a linear expression over the inputs: a coefficient
    /// for each input and then a constant.
    /// </summary>
    public sealed record Constraint(int[] Left, string Comparison, int[] Right);

    /// <summary>
    /// The function, its inputs, and what the exploration has found so far.
    ///
    /// A symbolic value is an array: the coefficient of each input, then a constant. With inputs x and
    /// y, [2, -1, 3] is 2*x - y + 3 and [0, 0, 7] is the number 7.
    /// </summary>
    public sealed class Explorer
    {
        private readonly Tracer _t;
        private readonly List<string> _inputs;
        private readonly int _lo;
        private readonly int _hi;
        private readonly List<Statement> _body;
        private readonly TracedGrid _code;
        private readonly int[] _executed;
        private readonly TracedNodes _tree;
        private readonly TracedSymbolStack _condition;
        private readonly List<Constraint> _constraints = [];
        private List<string> _names = []; // the variables assigned so far on this path, and their values
        private List<int[]> _values = [];

        public int Unroll { get; }
        public int Paths { get; private set; }
        public int SolverCalls { get; private set; }
        /// <summary>An input for each path that reaches fail().</summary>
        public List<int[]> Failures { get; } = [];
        /// <summary>How each path ended, and its condition.</summary>
        public List<(string Outcome, List<Constraint> Condition)> Outcomes { get; } = [];

        public Explorer(JsonElement input, Tracer t)
        {
            _t = t;
            _inputs = Strings(input.GetProperty("inputs"));
            if (_inputs.Count < 1 || _inputs.Count > 2)
            {
                throw new ArgumentException("one or two inputs");
            }
            _lo = input.GetProperty("domain")[0].GetInt32();
            _hi = input.GetProperty("domain")[1].GetInt32();
            Unroll = input.GetProperty("unroll").GetInt32();
            List<string> labels = [$"f({string.Join(", ", _inputs)}):"];
            _body = Parse(input.GetProperty("body"), 0, labels);
            _code = t.Table("code", labels, ["runs"]);
            _executed = new int[labels.Count];
            _tree = t.Nodes("paths", "tree");
            _condition = t.SymbolStack("path condition");
        }

        // -- symbolic values -----------------------------------------------------------

        private int[] Constant(int value)
        {
            int[] result = new int[_inputs.Count + 1];
            result[^1] = value;
            return result;
        }

        private static bool IsConstant(int[] value) => value[..^1].All(c => c == 0);

        private int[] Operand(string token)
        {
            if (_inputs.Contains(token))
            {
                int[] value = Constant(0);
                value[_inputs.IndexOf(token)] = 1;
                return value;
            }
            if (_names.Contains(token))
            {
                return _values[_names.IndexOf(token)];
            }
            if (token[0] >= 'a' && token[0] <= 'z')
            {
                throw new ArgumentException($"{token} is read before it is written");
            }
            return Constant(int.Parse(token));
        }

        /// <summary>The symbolic value of `operand` or `operand op operand`.</summary>
        private int[] Evaluate(IReadOnlyList<string> tokens)
        {
            int[] left = Operand(tokens[0]);
            if (tokens.Count == 1)
            {
                return left;
            }
            int[] right = Operand(tokens[2]);
            switch (tokens[1])
            {
                case "+":
                    return left.Zip(right, (a, b) => a + b).ToArray();
                case "-":
                    return left.Zip(right, (a, b) => a - b).ToArray();
                case "*":
                    if (IsConstant(left))
                    {
                        return right.Select(b => left[^1] * b).ToArray();
                    }
                    if (IsConstant(right))
                    {
                        return left.Select(a => a * right[^1]).ToArray();
                    }
                    throw new ArgumentException("a product of two unknowns is not linear");
                default:
                    throw new ArgumentException($"unknown operator {tokens[1]}");
            }
        }

        /// <summary>A linear expression as text, such as `x + 3` or `2*x - y`.</summary>
        private string Text(int[] value)
        {
            string text = "";
            for (int k = 0; k < _inputs.Count; k++)
            {
                int c = value[k];
                if (c == 0)
                {
                    continue;
                }
                string term = Math.Abs(c) == 1 ? _inputs[k] : $"{Math.Abs(c)}*{_inputs[k]}";
                if (text == "")
                {
                    text = c > 0 ? term : $"-{term}";
                }
                else
                {
                    text += c > 0 ? $" + {term}" : $" - {term}";
                }
            }
            int constant = value[^1];
            if (text == "")
            {
                return constant.ToString();
            }
            if (constant > 0)
            {
                text += $" + {constant}";
            }
            else if (constant < 0)
            {
                text += $" - {-constant}";
            }
            return text;
        }

        private string Describe(Constraint constraint) =>
            $"{Text(constraint.Left)} {constraint.Comparison} {Text(constraint.Right)}";

        // -- the solver ----------------------------------------------------------------

        private bool Satisfied(int[] point)
        {
            foreach (Constraint constraint in _constraints)
            {
                long left = constraint.Left[^1];
                long right = constraint.Right[^1];
                for (int k = 0; k < point.Length; k++)
                {
                    left += (long)constraint.Left[k] * point[k];
                    right += (long)constraint.Right[k] * point[k];
                }
                if (!Holds(left, constraint.Comparison, right))
                {
                    return false;
                }
            }
            return true;
        }

        /// <summary>
        /// Try every combination of input values in the domain, smallest first. Returns the first one
        /// that satisfies the whole path condition (or null) and, if countAll, how many do.
        /// </summary>
        private (int[]? First, int Count) Solve(bool countAll)
        {
            SolverCalls++;
            int[]? first = null;
            int count = 0;
            int[] point = Enumerable.Repeat(_lo, _inputs.Count).ToArray();
            while (true)
            {
                if (Satisfied(point))
                {
                    count++;
                    first ??= (int[])point.Clone();
                    if (!countAll)
                    {
                        break;
                    }
                }
                int k = point.Length - 1;
                while (k >= 0 && point[k] == _hi)
                {
                    point[k] = _lo;
                    k--;
                }
                if (k < 0)
                {
                    break;
                }
                point[k]++;
            }
            return (first, count);
        }

        // -- exploration ---------------------------------------------------------------

        /// <summary>A path has ended at this node of the tree.</summary>
        private void Finish(TracedNode node, string outcome, string state)
        {
            Paths++;
            _t.Set("paths", Paths);
            Outcomes.Add((outcome, _constraints.ToList()));
            node.Note(outcome);
            node.Mark(state);
        }

        /// <summary>
        /// Add a constraint to the path condition and a child to the tree. If nothing in the domain
        /// satisfies the condition any more, the path is dropped and null is returned.
        /// </summary>
        private TracedNode? Branch(TracedNode node, string field, string label, Constraint constraint)
        {
            TracedNode child = _tree.Create(0, label);
            node.SetChild(field, child);
            _constraints.Add(constraint);
            _condition.Push(Describe(constraint));
            (int[]? model, _) = Solve(false);
            _t.Set("solver calls", SolverCalls);
            if (model is null)
            {
                child.Note("unsat");
                child.Mark("rejected");
                Leave();
                return null;
            }
            return child;
        }

        /// <summary>Back out of the branch taken last.</summary>
        private void Leave()
        {
            _constraints.RemoveAt(_constraints.Count - 1);
            _condition.Pop();
        }

        /// <summary>
        /// Run the statements still to do on this path. `work` is a stack of (statements, index of the
        /// next one); `unrolled` counts the loop iterations taken so far on this path.
        /// </summary>
        private void Explore(List<(List<Statement> Statements, int Next)> work, TracedNode node, int unrolled)
        {
            while (work.Count > 0)
            {
                (List<Statement> statements, int k) = work[^1];
                if (k == statements.Count)
                {
                    work.RemoveAt(work.Count - 1);
                    continue;
                }
                work[^1] = (statements, k + 1);
                Statement statement = statements[k];
                _executed[statement.Row]++;
                _code.Set(statement.Row, 0, _executed[statement.Row]);
                if (statement.Kind == "def")
                {
                    int[] value = Evaluate(statement.Tokens);
                    if (_names.Contains(statement.Target))
                    {
                        _values[_names.IndexOf(statement.Target)] = value;
                    }
                    else
                    {
                        _names.Add(statement.Target);
                        _values.Add(value);
                    }
                    _t.Set(statement.Target, Text(value));
                    continue;
                }
                if (statement.Kind == "fail")
                {
                    (int[]? model, int count) = Solve(true);
                    _t.Set("solver calls", SolverCalls);
                    Failures.Add(model!);
                    Finish(node, "BUG", "target");
                    int total = 1;
                    for (int i = 0; i < _inputs.Count; i++)
                    {
                        total *= _hi - _lo + 1;
                    }
                    string found = string.Join(", ", _inputs.Select((name, i) => $"{name} = {model![i]}"));
                    _t.Note($"fail() is reached. Solving the path condition gives {found}; {count} of the "
                        + $"{total} possible inputs take this path");
                    return;
                }
                int[] left = Evaluate([statement.Tokens[0]]);
                int[] right = Evaluate([statement.Tokens[2]]);
                string comparison = statement.Tokens[1];
                bool loop = statement.Kind == "while";
                if (IsConstant(left) && IsConstant(right))
                {
                    // Nothing unknown in the condition: only one way to go, and no fork.
                    if (Holds(left[^1], comparison, right[^1]))
                    {
                        if (loop)
                        {
                            if (unrolled == Unroll)
                            {
                                Finish(node, "cut", "frontier");
                                return;
                            }
                            unrolled++;
                            work[^1] = (statements, k); // after the body, test the condition again
                        }
                        work.Add((statement.Then, 0));
                    }
                    else if (!loop)
                    {
                        work.Add((statement.Otherwise, 0));
                    }
                    continue;
                }
                List<string> names = [.. _names];
                List<int[]> values = [.. _values];
                List<(List<Statement>, int)> below = work.GetRange(0, work.Count - 1);
                string source = $"{statement.Tokens[0]}{comparison}{statement.Tokens[2]}";
                TracedNode? child = Branch(node, "0", source, new Constraint(left, comparison, right));
                if (child is not null)
                {
                    if (loop && unrolled == Unroll)
                    {
                        Finish(child, "cut", "frontier");
                    }
                    else if (loop)
                    {
                        Explore([.. below, (statements, k), (statement.Then, 0)], child, unrolled + 1);
                    }
                    else
                    {
                        Explore([.. below, (statements, k + 1), (statement.Then, 0)], child, unrolled);
                    }
                    Leave();
                }
                for (int i = 0; i < _names.Count; i++) // the other branch starts from the values at the fork
                {
                    if (i >= names.Count)
                    {
                        _t.Set(_names[i], null);
                    }
                    else if (!_values[i].SequenceEqual(values[i]))
                    {
                        _t.Set(names[i], Text(values[i]));
                    }
                }
                (_names, _values) = (names, values);
                source = $"{statement.Tokens[0]}{Negated(comparison)}{statement.Tokens[2]}";
                child = Branch(node, "1", source, new Constraint(left, Negated(comparison), right));
                if (child is not null)
                {
                    Explore([.. below, (statements, k + 1), (statement.Otherwise, 0)], child, unrolled);
                    Leave();
                }
                return;
            }
            Finish(node, "ok", "done");
        }

        public void Run()
        {
            TracedNode root = _tree.Create(0, "start");
            Explore([(_body, 0)], root, 0);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Ends normally");
        t.Legend("target", "Reaches fail()");
        t.Legend("rejected", "No input takes this path");
        t.Legend("frontier", "Cut off: loop limit reached");
        var explorer = new Explorer(input, t);
        explorer.Run();
        int cut = explorer.Outcomes.Count(o => o.Outcome == "cut");
        string summary = $"{explorer.Paths} paths explored with {explorer.SolverCalls} solver calls; "
            + $"{explorer.Failures.Count} reach fail()";
        if (cut > 0)
        {
            summary += $"; {cut} cut off after {explorer.Unroll} loop iterations, so longer runs were not examined";
        }
        t.Note(summary);
    }
}
