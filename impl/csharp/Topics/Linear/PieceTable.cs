// Piece table: a document kept as a list of pieces, each a span of one of two buffers. The original
// text is never changed and typed text is only ever appended to the add buffer, so an edit changes
// the list of pieces and never moves the text.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// The document is the pieces read in order. A piece says which buffer, where in it, and how long.
/// Each piece is a node in a linked list; its value is its length, and it shows the text it stands for.
/// </summary>
public sealed class PieceTable
{
    private const int Original = 0;
    private const int Add = 1;

    private readonly TracedText[] _buffers;
    private readonly TracedNodes _list;
    private readonly List<int> _bufferOf = []; // _bufferOf[node.Id]: which buffer the piece is a span of
    private readonly List<int> _startOf = []; // _startOf[node.Id]: where in that buffer it starts
    private TracedNode? _head;
    private int _shown = -1; // the buffer in which a piece's span is highlighted, or -1

    public PieceTable(Tracer t, string text)
    {
        _buffers = [t.Text("original", text), t.Text("add buffer", "")];
        _list = t.Nodes("pieces", "list");
        if (text.Length > 0)
        {
            _head = Piece(Original, 0, text.Length);
        }
        _list.Pointer("head", _head);
    }

    /// <summary>A new piece: <paramref name="length"/> characters of a buffer from <paramref name="start"/>.</summary>
    private TracedNode Piece(int buffer, int start, int length)
    {
        TracedNode node = _list.Create(length); // drawn as its length: a span of text does not fit a node
        _bufferOf.Add(buffer);
        _startOf.Add(start);
        node.Note((buffer == Original ? "orig " : "add ") + start);
        return node;
    }

    /// <summary>Highlight in its buffer the span a piece stands for, or no span if <paramref name="node"/> is null.</summary>
    private void ShowSpan(TracedNode? node)
    {
        int buffer = node is null ? -1 : _bufferOf[node.Id];
        if (_shown != -1 && _shown != buffer)
        {
            _buffers[_shown].Range("piece", 0, -1);
        }
        if (node is not null)
        {
            int start = _startOf[node.Id];
            _buffers[buffer].Range("piece", start, start + node.Peek() - 1);
        }
        _shown = buffer;
    }

    /// <summary>
    /// Make a piece boundary at <paramref name="position"/> and return the pieces either side of it.
    /// Walk the list, skipping whole pieces. If the position falls inside a piece, replace that
    /// piece by two: the characters before the position and those from it on.
    /// </summary>
    private (TracedNode? Before, TracedNode? After) SplitAt(int position)
    {
        TracedNode? before = null;
        TracedNode? node = _head;
        while (node is not null)
        {
            _list.Pointer("cur", node);
            ShowSpan(node);
            int length = node.Value();
            if (position < length)
            {
                break;
            }
            position -= length; // the whole piece comes before the position
            before = node;
            node = node.Next;
        }
        _list.Drop("cur");
        ShowSpan(null);
        if (node is null || position == 0)
        {
            return (before, node);
        }
        // The position is inside this piece: split it in two.
        int buffer = _bufferOf[node.Id];
        int start = _startOf[node.Id];
        TracedNode left = Piece(buffer, start, position);
        TracedNode right = Piece(buffer, start + position, node.Peek() - position);
        left.SetNext(right);
        right.SetNext(node.Next);
        Link(before, left);
        _list.Free(node);
        return (left, right);
    }

    /// <summary>Make <paramref name="node"/> follow <paramref name="before"/>, or be the first piece if <paramref name="before"/> is null.</summary>
    private void Link(TracedNode? before, TracedNode? node)
    {
        if (before is null)
        {
            _head = node;
            _list.Pointer("head", node);
        }
        else
        {
            before.SetNext(node);
        }
    }

    /// <summary>Insert text before character <paramref name="position"/>: append it to the add buffer and link in one new piece.</summary>
    public void Insert(int position, string text)
    {
        var (before, after) = SplitAt(position);
        int start = _buffers[Add].Length;
        _buffers[Add].Append(text);
        TracedNode node = Piece(Add, start, text.Length);
        node.SetNext(after);
        Link(before, node);
    }

    /// <summary>Delete <paramref name="count"/> characters from <paramref name="position"/>: cut at both ends and unlink the pieces between.</summary>
    public void Delete(int position, int count)
    {
        TracedNode? last = SplitAt(position + count).After;
        var (before, node) = SplitAt(position);
        Link(before, last);
        while (node != last)
        {
            TracedNode? following = node!.Next;
            _list.Free(node);
            node = following;
        }
    }

    /// <summary>The document, untraced: the pieces' text in order.</summary>
    public override string ToString()
    {
        var text = new StringBuilder();
        for (TracedNode? node = _head; node is not null; node = node.Next)
        {
            text.Append(_buffers[_bufferOf[node.Id]].ToString(), _startOf[node.Id], node.Peek());
        }
        return text.ToString();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var table = new PieceTable(t, input.GetProperty("text").GetString()!);
        t.Set("document", table.ToString());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            int position = operation[1].GetInt32();
            if (operation[0].GetString() == "insert")
            {
                string text = operation[2].GetString()!;
                t.Note($"Insert \"{text}\" before character {position}");
                table.Insert(position, text);
            }
            else
            {
                int count = operation[2].GetInt32();
                t.Note($"Delete {count} characters from character {position}");
                table.Delete(position, count);
            }
            t.Set("document", table.ToString());
        }
    }
}
