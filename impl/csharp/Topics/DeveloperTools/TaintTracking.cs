// Taint tracking: mark what untrusted sources return, carry the mark through assignments, joins and
// calls without running the program, and report every path by which it reaches a call that acts. One
// real run of the program then shows which of the reported flows actually happen.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class TaintTracking
{
    /// <summary>
    /// A variable (its column in the table), a number, or a piece of text. Variable is -1 for a
    /// literal; Number is null for a variable or for text.
    /// </summary>
    public sealed record Operand(int Variable, int? Number);

    /// <summary>
    /// One statement and its row in the table of code.
    ///
    /// Kind is "def" (target = operand, or target = operand + operand), "call" (a call, with or
    /// without a target) or "if" (`operand comparison operand`, then, otherwise).
    /// </summary>
    public sealed class Statement(string kind, int row)
    {
        public string Kind { get; } = kind;
        public int Row { get; } = row;
        public int Target { get; set; } = -1;
        public string Callee { get; set; } = "";
        public List<Operand> Operands { get; set; } = [];
        public string Comparison { get; set; } = "";
        public List<Statement> Then { get; set; } = [];
        public List<Statement> Otherwise { get; set; } = [];
    }

    /// <summary>A helper function: parameters, body and the variable it returns.</summary>
    public sealed class Function(string name)
    {
        public string Name { get; } = name;
        public List<int> Params { get; set; } = [];
        public List<int> Locals { get; set; } = [];
        public List<Statement> Body { get; set; } = [];
        public int Result { get; set; } = -1;
        public int HeaderRow { get; set; } = -1;
        public int ReturnRow { get; set; } = -1;
    }

    private static List<string> Strings(JsonElement items) => items.EnumerateArray().Select(e => e.GetString()!).ToList();

    /// <summary>A main body and helper functions, turned into statements, lines of code and variables.</summary>
    public sealed class Program
    {
        public List<string> Sources { get; }
        public List<string> Sanitisers { get; }
        public List<string> Sinks { get; }
        /// <summary>The lines of code.</summary>
        public List<string> Labels { get; private set; } = [];
        /// <summary>The columns: every variable of the main body, then of each function.</summary>
        public List<string> Variables { get; } = [];
        /// <summary>Which function each variable belongs to, -1 for the main body.</summary>
        public List<int> Scope { get; } = [];
        /// <summary>The lines that call a source; taint label k comes from SourceRows[k].</summary>
        public List<int> SourceRows { get; } = [];
        public List<Function> Functions { get; } = [];
        public List<Statement> Body { get; }

        public Program(JsonElement input)
        {
            Sources = Strings(input.GetProperty("sources"));
            Sanitisers = Strings(input.GetProperty("sanitisers"));
            Sinks = Strings(input.GetProperty("sinks"));
            List<JsonElement> specs = input.TryGetProperty("functions", out JsonElement helpers)
                ? helpers.EnumerateArray().ToList()
                : [];
            foreach (JsonElement spec in specs)
            {
                Functions.Add(new Function(spec.GetProperty("name").GetString()!));
            }
            Body = Parse(input.GetProperty("body"), -1, 0);
            for (int k = 0; k < specs.Count; k++)
            {
                Function function = Functions[k];
                List<string> parameters = Strings(specs[k].GetProperty("params"));
                string result = specs[k].GetProperty("result").GetString()!;
                function.HeaderRow = Labels.Count;
                Labels.Add($"def {function.Name}({string.Join(", ", parameters)}):");
                function.Params = parameters.Select(name => Variable(name, k)).ToList();
                function.Body = Parse(specs[k].GetProperty("body"), k, 1);
                function.Result = Variable(result, k);
                function.ReturnRow = Labels.Count;
                Labels.Add($"  return {result}");
                function.Locals = Enumerable.Range(0, Variables.Count).Where(v => Scope[v] == k).ToList();
            }
            Labels = Labels.Select((label, row) => $"{row + 1}: {label}").ToList();
        }

        /// <summary>The column of a variable, adding one the first time the name is met in its scope.</summary>
        private int Variable(string name, int scope)
        {
            for (int v = 0; v < Variables.Count; v++)
            {
                if (Variables[v] == name && Scope[v] == scope)
                {
                    return v;
                }
            }
            Variables.Add(name);
            Scope.Add(scope);
            return Variables.Count - 1;
        }

        private Operand ReadOperand(string token, int scope)
        {
            if (token[0] >= 'a' && token[0] <= 'z')
            {
                return new Operand(Variable(token, scope), null);
            }
            if (token[0] == '-' || (token[0] >= '0' && token[0] <= '9'))
            {
                return new Operand(-1, int.Parse(token));
            }
            return new Operand(-1, null);
        }

        public Function? Find(string name) => Functions.FirstOrDefault(function => function.Name == name);

        private List<Statement> Parse(JsonElement source, int scope, int depth)
        {
            string indent = new(' ', 2 * depth);
            List<Statement> result = [];
            foreach (JsonElement item in source.EnumerateArray())
            {
                int row = Labels.Count;
                Statement statement;
                if (item.TryGetProperty("if", out JsonElement test))
                {
                    statement = new Statement("if", row);
                    List<string> condition = Strings(test);
                    statement.Operands = [ReadOperand(condition[0], scope), ReadOperand(condition[2], scope)];
                    statement.Comparison = condition[1];
                    Labels.Add($"{indent}if {string.Join(" ", condition)}:");
                    statement.Then = Parse(item.GetProperty("then"), scope, depth + 1);
                    if (item.TryGetProperty("else", out JsonElement otherwise) && otherwise.GetArrayLength() > 0)
                    {
                        Labels.Add($"{indent}else:");
                        statement.Otherwise = Parse(otherwise, scope, depth + 1);
                    }
                }
                else if (item.TryGetProperty("call", out JsonElement callee))
                {
                    statement = new Statement("call", row) { Callee = callee.GetString()! };
                    List<string> arguments = Strings(item.GetProperty("args"));
                    statement.Operands = arguments.Select(token => ReadOperand(token, scope)).ToList();
                    string text = $"{statement.Callee}({string.Join(", ", arguments)})";
                    bool assigns = item.TryGetProperty("def", out JsonElement target);
                    if (assigns)
                    {
                        text = $"{target.GetString()} = {text}";
                    }
                    if (Sources.Contains(statement.Callee))
                    {
                        SourceRows.Add(row);
                    }
                    Labels.Add(indent + text);
                    if (assigns)
                    {
                        statement.Target = Variable(target.GetString()!, scope);
                    }
                }
                else
                {
                    statement = new Statement("def", row);
                    List<string> tokens = Strings(item.GetProperty("expr"));
                    string name = item.GetProperty("def").GetString()!;
                    for (int k = 0; k < tokens.Count; k += 2)
                    {
                        statement.Operands.Add(ReadOperand(tokens[k], scope));
                    }
                    Labels.Add($"{indent}{name} = {string.Join(" ", tokens)}");
                    statement.Target = Variable(name, scope);
                }
                result.Add(statement);
            }
            return result;
        }
    }

    /// <summary>
    /// Follow taint through the program text. Both arms of every `if` are followed, and what either
    /// leaves tainted stays tainted after it.
    ///
    /// _state[v][k] says how taint label k reached variable v: the number of the last step of its
    /// route, or -1 if it has not. A step is a cell of the table, and the step before it.
    /// </summary>
    public sealed class StaticAnalysis
    {
        private readonly Program _program;
        private readonly TracedGrid _table;
        private readonly TracedGrid _flows;
        private readonly Tracer _t;
        private readonly int _count;
        private readonly List<int> _stepRow = [];
        private readonly List<int> _stepColumn = [];
        private readonly List<int> _stepBefore = [];
        private int[][] _state;
        private readonly List<string> _calling = [];

        /// <summary>The flows reported: (label, row of the sink).</summary>
        public List<(int Label, int Row)> Found { get; } = [];

        public StaticAnalysis(Program program, TracedGrid table, TracedGrid flows, Tracer t)
        {
            _program = program;
            _table = table;
            _flows = flows;
            _t = t;
            _count = program.SourceRows.Count;
            _state = program.Variables.Select(_ => Clean()).ToArray();
        }

        private int[] Clean() => Enumerable.Repeat(-1, _count).ToArray();

        private int Step(int row, int column, int before)
        {
            _stepRow.Add(row);
            _stepColumn.Add(column);
            _stepBefore.Add(before);
            return _stepRow.Count - 1;
        }

        /// <summary>Write which sources taint variable v into its cell on a line.</summary>
        private void Show(int row, int v)
        {
            List<string> numbers = [];
            for (int k = 0; k < _count; k++)
            {
                if (_state[v][k] != -1)
                {
                    numbers.Add((k + 1).ToString());
                }
            }
            if (numbers.Count > 0)
            {
                _table.SetText(row, v, "S" + string.Join(",", numbers));
                _table.Mark(row, v, "target");
            }
            else
            {
                _table.SetText(row, v, "ok");
                _table.Mark(row, v, "done");
            }
        }

        /// <summary>The target carries every label that some operand carries.</summary>
        private void Assign(int row, int target, List<Operand> operands)
        {
            int[] merged = Clean();
            foreach (Operand operand in operands)
            {
                if (operand.Variable != -1)
                {
                    for (int k = 0; k < _count; k++)
                    {
                        if (merged[k] == -1 && _state[operand.Variable][k] != -1)
                        {
                            merged[k] = Step(row, target, _state[operand.Variable][k]);
                        }
                    }
                }
            }
            _state[target] = merged;
            Show(row, target);
        }

        /// <summary>A sink is called: each label on an argument is a flow from its source to here.</summary>
        private void Report(Statement statement)
        {
            foreach (Operand operand in statement.Operands)
            {
                if (operand.Variable == -1)
                {
                    continue;
                }
                Show(statement.Row, operand.Variable);
                for (int k = 0; k < _count; k++)
                {
                    int last = _state[operand.Variable][k];
                    if (last == -1 || Found.Contains((k, statement.Row)))
                    {
                        continue;
                    }
                    Found.Add((k, statement.Row));
                    List<int> rows = [];
                    while (last != -1)
                    {
                        _table.Mark(_stepRow[last], _stepColumn[last], "path");
                        rows.Add(_stepRow[last]);
                        last = _stepBefore[last];
                    }
                    rows.Reverse();
                    string route = string.Join(" > ", rows.Append(statement.Row).Select(r => r + 1));
                    int row = _flows.AddRow($"S{k + 1} to {statement.Callee}(): lines {route}");
                    _flows.Set(row, 0, rows.Count);
                    _t.Note($"Flow: what the source on line {_program.SourceRows[k] + 1} returned can reach "
                        + $"{statement.Callee}() on line {statement.Row + 1}");
                }
            }
        }

        private void Call(Statement statement)
        {
            int row = statement.Row;
            if (_program.Sources.Contains(statement.Callee))
            {
                if (statement.Target != -1)
                {
                    int k = _program.SourceRows.IndexOf(row);
                    _state[statement.Target] = Clean();
                    _state[statement.Target][k] = Step(row, statement.Target, -1);
                    Show(row, statement.Target);
                }
                return;
            }
            if (_program.Sinks.Contains(statement.Callee))
            {
                Report(statement);
            }
            Function? function = _program.Find(statement.Callee);
            if (function is not null)
            {
                if (_calling.Contains(function.Name))
                {
                    throw new ArgumentException("recursion is not supported");
                }
                _calling.Add(function.Name);
                List<int[]> arriving = []; // read every argument before any parameter is written
                foreach (Operand operand in statement.Operands)
                {
                    arriving.Add(operand.Variable == -1 ? Clean() : _state[operand.Variable]);
                }
                foreach (int v in function.Locals)
                {
                    _state[v] = Clean();
                }
                for (int p = 0; p < function.Params.Count; p++)
                {
                    int parameter = function.Params[p];
                    int[] labels = Clean();
                    for (int k = 0; k < _count; k++)
                    {
                        int before = arriving[p][k];
                        labels[k] = before == -1 ? -1 : Step(function.HeaderRow, parameter, before);
                    }
                    _state[parameter] = labels;
                    Show(function.HeaderRow, parameter);
                }
                Block(function.Body);
                Show(function.ReturnRow, function.Result);
                _calling.RemoveAt(_calling.Count - 1);
                if (statement.Target != -1)
                {
                    Assign(row, statement.Target, [new Operand(function.Result, null)]);
                }
                return;
            }
            if (statement.Target == -1)
            {
                return;
            }
            if (_program.Sanitisers.Contains(statement.Callee) || _program.Sinks.Contains(statement.Callee))
            {
                _state[statement.Target] = Clean(); // whatever went in, the result is clean
                Show(row, statement.Target);
            }
            else
            {
                Assign(row, statement.Target, statement.Operands); // an unknown function: assume the worst
            }
        }

        public void Block(List<Statement> statements)
        {
            foreach (Statement statement in statements)
            {
                if (statement.Kind == "def")
                {
                    Assign(statement.Row, statement.Target, statement.Operands);
                }
                else if (statement.Kind == "call")
                {
                    Call(statement);
                }
                else
                {
                    int[][] before = _state.Select(labels => (int[])labels.Clone()).ToArray();
                    Block(statement.Then);
                    int[][] afterThen = _state;
                    _state = before;
                    Block(statement.Otherwise);
                    for (int v = 0; v < _state.Length; v++) // tainted after the `if` when tainted at the end of either arm
                    {
                        for (int k = 0; k < _count; k++)
                        {
                            if (afterThen[v][k] != -1)
                            {
                                _state[v][k] = afterThen[v][k];
                            }
                        }
                    }
                }
            }
        }
    }

    /// <summary>
    /// Execute the program once, with a set of taint labels beside every value.
    ///
    /// A value is a number, or null for text, whose content is not modelled.
    /// </summary>
    public sealed class RealRun
    {
        private readonly Program _program;
        private readonly TracedGrid _table;
        private readonly int _ran; // the column that shows which lines ran
        private readonly int?[] _value;
        private readonly int[] _taint; // bit k is set when label k is on the value
        private int _depth;

        /// <summary>(label, row of the sink) for every tainted sink call.</summary>
        public List<(int Label, int Row)> Happened { get; } = [];

        public RealRun(Program program, TracedGrid table)
        {
            _program = program;
            _table = table;
            _ran = program.Variables.Count;
            _value = new int?[program.Variables.Count];
            _taint = new int[program.Variables.Count];
        }

        private (int? Value, int Taint) Read(Operand operand) =>
            operand.Variable == -1 ? (operand.Number, 0) : (_value[operand.Variable], _taint[operand.Variable]);

        private bool Compare(Statement statement)
        {
            int? left = Read(statement.Operands[0]).Value;
            int? right = Read(statement.Operands[1]).Value;
            if (left is null || right is null)
            {
                throw new ArgumentException("a condition must compare numbers");
            }
            return statement.Comparison switch
            {
                "==" => left == right,
                "!=" => left != right,
                "<" => left < right,
                ">" => left > right,
                _ => throw new ArgumentException($"unknown comparison {statement.Comparison}"),
            };
        }

        public void Block(List<Statement> statements)
        {
            foreach (Statement statement in statements)
            {
                _table.SetText(statement.Row, _ran, "✓");
                if (statement.Kind == "if")
                {
                    Block(Compare(statement) ? statement.Then : statement.Otherwise);
                    continue;
                }
                int? value = null;
                int taint = 0;
                for (int k = 0; k < statement.Operands.Count; k++)
                {
                    (int? number, int labels) = Read(statement.Operands[k]);
                    taint |= labels;
                    if (statement.Kind == "def") // a sum of numbers is a number; anything else is text
                    {
                        value = k == 0 ? number : value + number;
                    }
                }
                if (statement.Kind == "call")
                {
                    Function? function = _program.Find(statement.Callee);
                    if (_program.Sources.Contains(statement.Callee))
                    {
                        taint = 1 << _program.SourceRows.IndexOf(statement.Row);
                    }
                    else if (_program.Sinks.Contains(statement.Callee))
                    {
                        for (int k = 0; k < _program.SourceRows.Count; k++)
                        {
                            if ((taint >> k & 1) != 0 && !Happened.Contains((k, statement.Row)))
                            {
                                Happened.Add((k, statement.Row));
                            }
                        }
                        taint = 0;
                    }
                    else if (_program.Sanitisers.Contains(statement.Callee))
                    {
                        taint = 0;
                    }
                    else if (function is not null)
                    {
                        _depth++;
                        if (_depth > 20)
                        {
                            throw new ArgumentException("recursion is not supported");
                        }
                        List<(int? Value, int Taint)> arguments = statement.Operands.Select(Read).ToList();
                        for (int p = 0; p < function.Params.Count; p++)
                        {
                            (_value[function.Params[p]], _taint[function.Params[p]]) = arguments[p];
                        }
                        _table.SetText(function.HeaderRow, _ran, "✓");
                        Block(function.Body);
                        _table.SetText(function.ReturnRow, _ran, "✓");
                        (value, taint) = (_value[function.Result], _taint[function.Result]);
                        _depth--;
                    }
                }
                if (statement.Target != -1)
                {
                    _value[statement.Target] = value;
                    _taint[statement.Target] = taint;
                }
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Tainted");
        t.Legend("done", "Clean");
        t.Legend("path", "On a reported flow");
        t.Legend("visited", "Did not happen in the run");
        var program = new Program(input);
        TracedGrid table = t.Table("code", program.Labels, [.. program.Variables, "ran"]);
        TracedGrid flows = t.Table("flows", [], ["steps", "in the run"]);
        var analysis = new StaticAnalysis(program, table, flows, t);
        analysis.Block(program.Body);
        if (analysis.Found.Count == 0)
        {
            t.Note("No tainted value reaches a sink on any path through the program");
        }
        t.Note("Now one real run of the program, to see which lines execute and what the sinks really receive");
        var real = new RealRun(program, table);
        real.Block(program.Body);
        int confirmed = 0;
        for (int k = 0; k < analysis.Found.Count; k++)
        {
            if (real.Happened.Contains(analysis.Found[k]))
            {
                confirmed++;
                flows.SetText(k, 1, "yes");
                flows.Mark(k, 1, "target");
            }
            else
            {
                flows.SetText(k, 1, "no");
                flows.Mark(k, 1, "visited");
            }
        }
        t.Set("flows reported", analysis.Found.Count);
        t.Set("flows in the run", confirmed);
        if (confirmed < analysis.Found.Count)
        {
            t.Note("A reported flow did not happen: the analysis follows both arms of every branch, whatever the "
                + "condition says. It may raise a false alarm, but it does not miss a flow");
        }
    }
}
