// Shunting-yard: turn an infix expression into postfix with a stack of operators, then evaluate the postfix with a stack of values.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class ShuntingYard
{
    /// <summary>How tightly each operator binds. "(" binds least of all, so nothing is ever popped past it.</summary>
    private static int Precedence(char symbol) => symbol switch
    {
        '(' => 0,
        '+' or '-' => 1,
        '*' => 2,
        _ => 3, // '^'
    };

    private const char RightAssociative = '^'; // 2^3^2 is 2^(3^2); the others group to the left: 8-3-2 is (8-3)-2

    /// <summary>A linked stack of operators. Each node shows its operator and holds its precedence.</summary>
    private sealed class OperatorStack(Tracer t)
    {
        private readonly TracedNodes _nodes = t.Nodes("operators", "list");
        private TracedNode? _top;
        private readonly List<char> _symbols = []; // the operators from bottom to top, untraced
        private readonly List<int> _positions = []; // and where each stands in the expression

        public bool IsEmpty => _top == null;

        public void Push(char symbol, int position)
        {
            TracedNode node = _nodes.Create(Precedence(symbol), symbol.ToString());
            if (_top != null)
            {
                node.SetNext(_top);
            }
            _top = node;
            _nodes.Pointer("top", node);
            _symbols.Add(symbol);
            _positions.Add(position);
        }

        /// <summary>Take the top operator off: its symbol and where it stands in the expression.</summary>
        public (char Symbol, int Position) Pop()
        {
            TracedNode node = _top!;
            _top = node.Next;
            _nodes.Pointer("top", _top);
            _nodes.Free(node);
            var popped = (_symbols[^1], _positions[^1]);
            _symbols.RemoveAt(_symbols.Count - 1);
            _positions.RemoveAt(_positions.Count - 1);
            return popped;
        }

        public int TopPrecedence() => _top!.Value();
    }

    /// <summary>
    /// Read the infix expression once, left to right. Numbers go straight to the output; operators wait on the stack.
    /// An operator waits until one that binds less tightly arrives, so everything popped before
    /// it binds at least as tightly and belongs in the output first.
    /// </summary>
    public static TracedText ToPostfix(TracedText expression, Tracer t)
    {
        TracedText output = t.Text("output", "");
        output.Align(expression, 0);
        var operators = new OperatorStack(t);

        void PopToOutput()
        {
            var (symbol, position) = operators.Pop();
            output.Append(symbol.ToString());
            expression.Mark(position, "done");
        }

        for (int i = 0; i < expression.Length; i++)
        {
            expression.Pointer("i", i);
            char token = expression.Get(i);
            if (char.IsAsciiDigit(token))
            {
                output.Append(token.ToString());
                expression.Mark(i, "done");
            }
            else if (token == '(')
            {
                operators.Push(token, i);
                expression.Mark(i, "frontier");
            }
            else if (token == ')')
            {
                while (operators.TopPrecedence() != Precedence('('))
                {
                    PopToOutput();
                }
                int opening = operators.Pop().Position; // parentheses never reach the output
                expression.Mark(opening, "rejected");
                expression.Mark(i, "rejected");
            }
            else
            {
                int mine = Precedence(token);
                while (!operators.IsEmpty)
                {
                    int above = operators.TopPrecedence();
                    if (above < mine || (above == mine && token == RightAssociative))
                    {
                        break;
                    }
                    PopToOutput();
                }
                operators.Push(token, i);
                expression.Mark(i, "frontier");
            }
        }
        expression.Pointer("i", -1);
        while (!operators.IsEmpty)
        {
            PopToOutput();
        }
        return output;
    }

    private static int Apply(char op, int a, int b)
    {
        if (op == '+') return a + b;
        if (op == '-') return a - b;
        if (op == '*') return a * b;
        int power = 1; // '^': b is never negative
        for (int k = 0; k < b; k++) power *= a;
        return power;
    }

    /// <summary>Evaluate postfix with a stack of values: a number is pushed; an operator pops two and pushes the result.</summary>
    public static int Evaluate(TracedText postfix, Tracer t)
    {
        TracedStack values = t.Stack("values");
        for (int i = 0; i < postfix.Length; i++)
        {
            postfix.Pointer("i", i);
            char token = postfix.Get(i);
            if (char.IsAsciiDigit(token))
            {
                values.Push(token - '0');
            }
            else
            {
                int b = values.Pop(); // the right operand is on top
                int a = values.Pop();
                values.Push(Apply(token, a, b));
            }
        }
        postfix.Pointer("i", -1);
        return values.Pop();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "On the stack");
        t.Legend("done", "In the output");
        t.Legend("rejected", "Dropped");
        TracedText expression = t.Text("expression", input.GetProperty("expression").GetString()!);
        t.Note("Precedence: ^ binds tightest, then *, then + and -. Equal operators group to the left, except ^");
        TracedText postfix = ToPostfix(expression, t);
        t.Note("The postfix needs no parentheses and no precedence: evaluate it left to right with a stack of values");
        int result = Evaluate(postfix, t);
        t.Set("result", result);
    }
}
