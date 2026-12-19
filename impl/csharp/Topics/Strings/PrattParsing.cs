// Pratt parsing: one loop parses every operator. Each operator has a left and a right binding
// power; the loop keeps extending the expression on its left while the next operator binds at
// least as tightly as the caller asked for. The tree is then compiled to the bytecode of a stack
// machine, which runs it.
//
// Expressions hold whole numbers, + - * ^, prefix minus, parentheses and calls of max, min and abs.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class PrattParsing
{
    private const int Left = 0, Right = 1; // the columns of the binding power table
    private static readonly string[] Rows = ["+ -", "*", "^", "prefix -", "call ("];
    private const int Add = 0, Mul = 1, Pow = 2, Prefix = 3, Call = 4;
    private static readonly (int Left, int Right)[] Powers = [(10, 11), (20, 21), (31, 30), (0, 25), (40, 0)]; // ^ binds right to left: its right power is lower

    private static string Opcode(string op) => op switch
    {
        "+" => "add",
        "-" => "sub",
        "*" => "mul",
        _ => "pow",
    };

    private static bool IsNumber(string token) => token != "" && char.IsAsciiDigit(token[0]);
    private static bool IsName(string token) => token != "" && char.IsAsciiLetter(token[0]);

    /// <summary>The tokens of the source, each with where it starts and ends (inclusive).</summary>
    public static List<(string Text, int Start, int End)> Tokenize(string source)
    {
        var tokens = new List<(string, int, int)>();
        int i = 0;
        while (i < source.Length)
        {
            int start = i;
            if (source[i] == ' ')
            {
                i++;
                continue;
            }
            if (char.IsAsciiDigit(source[i]))
            {
                while (i < source.Length && char.IsAsciiDigit(source[i])) i++;
            }
            else if (char.IsAsciiLetter(source[i]))
            {
                while (i < source.Length && char.IsAsciiLetter(source[i])) i++;
            }
            else
            {
                i++;
            }
            tokens.Add((source[start..i], start, i - 1));
        }
        return tokens;
    }

    /// <summary>Parses the tokens into a tree of nodes, reading binding powers from the table.</summary>
    public sealed class Parser
    {
        private readonly TracedText _text;
        private readonly TracedGrid _powers;
        private readonly Tracer _t;
        private readonly List<(string Text, int Start, int End)> _tokens;
        private int _next;
        public readonly TracedNodes Tree;
        public readonly Dictionary<int, string> Kinds = []; // what each node of the tree stands for, by node id
        public readonly Dictionary<int, string> Labels = []; // and the text it shows

        public Parser(TracedText text, TracedGrid powers, Tracer t)
        {
            _text = text;
            _powers = powers;
            _t = t;
            _tokens = Tokenize(text.ToString());
            _next = 0;
            Tree = t.Nodes("tree", "tree");
        }

        private string Peek() => _next < _tokens.Count ? _tokens[_next].Text : "";

        /// <summary>Consume the next token and show it consumed.</summary>
        private string Take()
        {
            var (token, start, end) = _tokens[_next];
            _next++;
            _text.Range("token", start, end);
            for (int i = start; i <= end; i++) _text.Mark(i, "done");
            return token;
        }

        private void Expect(string token)
        {
            if (Peek() != token) throw new InvalidOperationException($"expected {token} at token {_next}");
            Take();
        }

        private TracedNode Node(string kind, string label, int value, List<TracedNode> children)
        {
            TracedNode made = Tree.Create(value, label);
            Kinds[made.Id] = kind;
            Labels[made.Id] = label;
            if (children.Count > 0) made.SetChildren(children);
            return made;
        }

        /// <summary>Parse an expression whose operators all bind at least <c>minPower</c> tightly to their left.</summary>
        private TracedNode Expression(int minPower)
        {
            _t.Enter("expression", [("min_power", minPower)]);
            string token = Take();
            // The token that starts an expression: a number, a name, a prefix minus or an opening parenthesis.
            TracedNode left;
            if (IsNumber(token))
            {
                left = Node("number", token, int.Parse(token), []);
            }
            else if (IsName(token))
            {
                left = Node("name", token, 0, []);
            }
            else if (token == "-")
            {
                int power = _powers.Get(Prefix, Right);
                TracedNode negation = Node("neg", "neg", 0, []);
                TracedNode operand = Expression(power);
                negation.SetChildren([operand]);
                left = negation;
            }
            else if (token == "(")
            {
                left = Expression(0);
                Expect(")");
            }
            else
            {
                throw new InvalidOperationException($"unexpected {token}");
            }
            // Operators that follow: each takes what is on its left if it binds tightly enough.
            while (Peek() is "+" or "-" or "*" or "^" or "(")
            {
                string op = Peek();
                int row = op == "(" ? Call : (op is "+" or "-" ? Add : (op == "*" ? Mul : Pow));
                int power = _powers.Get(row, Left);
                if (power < minPower)
                {
                    // The operator waiting in the caller binds more tightly: it takes `left`.
                    _t.Note($"{op} binds with {power} < {minPower}: return, and the operator before takes the operand");
                    break;
                }
                Take();
                if (op == "(")
                {
                    TracedNode call = Node("call", Labels[left.Id] + "()", 0, [left]);
                    var arguments = new List<TracedNode> { left };
                    if (Peek() != ")")
                    {
                        arguments.Add(Expression(0));
                        call.SetChildren(arguments);
                        while (Peek() == ",")
                        {
                            Take();
                            arguments.Add(Expression(0));
                            call.SetChildren(arguments);
                        }
                    }
                    Expect(")");
                    left = call;
                }
                else
                {
                    int rightPower = _powers.Get(row, Right);
                    TracedNode binary = Node("binary", op, 0, [left]);
                    TracedNode right = Expression(rightPower);
                    binary.SetChildren([left, right]);
                    left = binary;
                }
            }
            _t.Exit();
            return left;
        }

        public TracedNode Parse()
        {
            TracedNode root = Expression(0);
            if (_next < _tokens.Count) throw new InvalidOperationException($"unexpected {Peek()} after the expression");
            _text.Range("token", 1, 0);
            return root;
        }
    }

    /// <summary>Post-order: the code of the operands, then the instruction that combines them.</summary>
    public static void CompileTree(TracedNode node, Parser parser, TracedGrid code, List<(string Op, int Argument)> program)
    {
        string kind = parser.Kinds[node.Id];
        List<TracedNode> children = node.Children();
        if (kind == "number")
        {
            Emit(code, program, "push", node.Peek());
        }
        else if (kind == "neg")
        {
            CompileTree(children[0], parser, code, program);
            Emit(code, program, "neg", 0);
        }
        else if (kind == "binary")
        {
            CompileTree(children[0], parser, code, program);
            CompileTree(children[1], parser, code, program);
            Emit(code, program, Opcode(parser.Labels[node.Id]), 0);
        }
        else if (kind == "call")
        {
            for (int i = 1; i < children.Count; i++) CompileTree(children[i], parser, code, program);
            children[0].Mark("path");  // the name of the function, compiled into the call instruction
            Emit(code, program, parser.Labels[children[0].Id], children.Count - 1);
        }
        else
        {
            throw new InvalidOperationException($"{parser.Labels[node.Id]} is not called");
        }
        node.Mark("path");
    }

    /// <summary>Append an instruction: its operation and, for push and calls, its argument.</summary>
    public static void Emit(TracedGrid code, List<(string Op, int Argument)> program, string op, int argument)
    {
        int row = code.AddRow(program.Count.ToString());
        code.SetText(row, 0, op);
        if (op is "push" or "max" or "min" or "abs") code.Set(row, 1, argument);
        program.Add((op, argument));
    }

    private static int Power(int b, int exponent)
    {
        int result = 1;
        for (int k = 0; k < exponent; k++) result *= b;
        return result;
    }

    /// <summary>Run the bytecode: every instruction takes its operands off the stack and pushes its result.</summary>
    public static int Execute(TracedGrid code, List<(string Op, int Argument)> program, Tracer t)
    {
        TracedStack stack = t.Stack("stack");
        for (int pc = 0; pc < program.Count; pc++)
        {
            if (pc > 0) code.Mark(pc - 1, 0, "done");
            code.Mark(pc, 0, "active");
            var (op, argument) = program[pc];
            if (op == "push")
            {
                stack.Push(argument);
            }
            else if (op == "neg")
            {
                stack.Push(-stack.Pop());
            }
            else if (op is "max" or "min" or "abs")
            {
                int best = stack.Pop();
                for (int k = 0; k < argument - 1; k++)
                {
                    int value = stack.Pop();
                    if ((op == "max" && value > best) || (op == "min" && value < best)) best = value;
                }
                if (op == "abs" && best < 0) best = -best;
                stack.Push(best);
            }
            else
            {
                int b = stack.Pop(); // the right operand is on top
                int a = stack.Pop();
                if (op == "add") stack.Push(a + b);
                else if (op == "sub") stack.Push(a - b);
                else if (op == "mul") stack.Push(a * b);
                else stack.Push(Power(a, b));
            }
        }
        code.Mark(program.Count - 1, 0, "done");
        return stack.Pop();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Read");
        t.Legend("path", "Compiled");
        TracedGrid powers = t.Table("binding powers", Rows, ["left", "right"]);
        for (int row = 0; row < Rows.Length; row++)
        {
            var (left, right) = Powers[row];
            if (row == Prefix) powers.SetText(row, Left, "-");
            else powers.Set(row, Left, left);
            if (row == Call) powers.SetText(row, Right, "-");
            else powers.Set(row, Right, right);
        }
        TracedText text = t.Text("source", input.GetProperty("expression").GetString()!);
        var parser = new Parser(text, powers, t);
        TracedNode root = parser.Parse();
        t.Note("Compile the tree in post-order: operands first, then the operation that uses them");
        TracedGrid code = t.Table("bytecode", [], ["op", "arg"]);
        var program = new List<(string Op, int Argument)>();
        CompileTree(root, parser, code, program);
        int result = Execute(code, program, t);
        t.Set("result", result);
    }
}
