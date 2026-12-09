// Recursive descent: one function per rule of the grammar, each calling the others, build the parse tree of an expression.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

/// <summary>
/// Parses and evaluates expressions of single digits, +, -, * and parentheses.
/// <code>
/// expr   = term { ("+" | "-") term }
/// term   = factor { "*" factor }
/// factor = digit | "(" expr ")"
/// </code>
/// Each rule is a method. A call of a method adds a node for its rule under the node of the
/// rule that called it, so the tree grows as the calls go deeper.
/// </summary>
public sealed class RecursiveDescentParsing
{
    /// <summary>The input does not follow the grammar.</summary>
    public sealed class ParseError(string message) : Exception(message);

    private readonly TracedText _text;
    private readonly Tracer _t;
    private readonly TracedNodes _tree;
    private int _pos;
    private readonly List<TracedNode> _pending = []; // the nodes of the rules still running, innermost last

    public RecursiveDescentParsing(TracedText text, Tracer t)
    {
        (_text, _t) = (text, t);
        _tree = t.Nodes("parse tree", "tree");
    }

    /// <summary>The next character, or '\0' at the end of the input.</summary>
    private char Peek() => _pos < _text.Length ? _text.Get(_pos) : '\0';

    /// <summary>A new node, hung under <paramref name="parent"/> after its other children.</summary>
    private TracedNode Add(TracedNode? parent, string label)
    {
        TracedNode node = _tree.Create(0, label);
        if (parent != null)
        {
            parent.SetChildren([.. parent.Children(), node]);
        }
        return node;
    }

    private TracedNode Open(string rule, TracedNode? parent)
    {
        _t.Enter(rule, [("pos", _pos)]);
        TracedNode node = Add(parent, rule);
        node.Mark("active");
        _pending.Add(node);
        return node;
    }

    private void Close(TracedNode node, int value)
    {
        node.Note($"={value}");
        node.Mark("done");
        _pending.RemoveAt(_pending.Count - 1);
        _t.Exit();
    }

    /// <summary>Consume the next character, which the caller has checked, as a leaf of the tree.</summary>
    private char Take(TracedNode parent)
    {
        char symbol = _text.Peek(_pos);
        TracedNode leaf = Add(parent, symbol.ToString());
        leaf.Mark("done");
        _text.Mark(_pos, "done");
        _pos++;
        _text.Pointer("pos", _pos);
        return symbol;
    }

    private ParseError Fail(string expected)
    {
        if (_pos < _text.Length)
        {
            _text.Mark(_pos, "rejected");
        }
        _t.Note($"Syntax error at position {_pos}: expected {expected}");
        return new ParseError($"expected {expected} at position {_pos}");
    }

    /// <summary>The value of the whole input. Throws ParseError if it is not an expression.</summary>
    public int Parse()
    {
        _text.Pointer("pos", 0);
        int value = Expr(null);
        if (_pos < _text.Length)
        {
            throw Fail("an operator or the end");
        }
        return value;
    }

    /// <summary>After an error, the rules still running fail too, innermost first.</summary>
    public void Abandon()
    {
        while (_pending.Count > 0)
        {
            _pending[^1].Mark("rejected");
            _pending.RemoveAt(_pending.Count - 1);
            _t.Exit();
        }
    }

    private int Expr(TracedNode? parent)
    {
        TracedNode node = Open("expr", parent);
        int value = Term(node);
        for (char ahead = Peek(); ahead is '+' or '-'; ahead = Peek())
        {
            char op = Take(node);
            int right = Term(node);
            value = op == '+' ? value + right : value - right;
        }
        Close(node, value);
        return value;
    }

    private int Term(TracedNode parent)
    {
        TracedNode node = Open("term", parent);
        int value = Factor(node);
        while (Peek() == '*')
        {
            Take(node);
            value *= Factor(node);
        }
        Close(node, value);
        return value;
    }

    private int Factor(TracedNode parent)
    {
        TracedNode node = Open("factor", parent);
        char ahead = Peek();
        int value;
        if (ahead == '(')
        {
            Take(node);
            value = Expr(node);
            if (Peek() != ')')
            {
                throw Fail(")");
            }
            Take(node);
        }
        else if (char.IsAsciiDigit(ahead))
        {
            value = Take(node) - '0';
        }
        else
        {
            throw Fail("a digit or (");
        }
        Close(node, value);
        return value;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Being parsed");
        t.Legend("done", "Parsed");
        t.Legend("rejected", "Failed");
        TracedText text = t.Text("input", input.GetProperty("expression").GetString()!);
        var parser = new RecursiveDescentParsing(text, t);
        int value;
        try
        {
            value = parser.Parse();
        }
        catch (ParseError)
        {
            parser.Abandon();
            return;
        }
        t.Set("value", value);
    }
}
