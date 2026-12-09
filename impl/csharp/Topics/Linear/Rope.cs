// A rope: a long string kept as a binary tree of short pieces, so that joining two strings,
// cutting one in two, inserting and deleting move a few links instead of copying the text.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// A string as a tree. A leaf holds a piece of the text; its value is the piece's length.
/// Every other node has two children, and its value is its weight: the number of characters
/// under its left child. The tree is not rebalanced.
/// </summary>
public sealed class Rope
{
    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly List<string> _text = []; // _text[id] is the piece held by leaf number id
    private TracedNode? _root;

    public Rope(Tracer t, List<string> pieces)
    {
        _t = t;
        _nodes = t.Nodes("rope", "tree");
        _root = Build(pieces, 0, pieces.Count);
        _nodes.Pointer("root", _root);
    }

    /// <summary>A new leaf holding a piece of text.</summary>
    private TracedNode Leaf(string piece)
    {
        TracedNode node = _nodes.Create(piece.Length, piece);
        while (_text.Count <= node.Id)
        {
            _text.Add("");
        }
        _text[node.Id] = piece;
        return node;
    }

    /// <summary>A balanced tree over pieces[lo..hi), or null if there are none.</summary>
    private TracedNode? Build(List<string> pieces, int lo, int hi)
    {
        if (lo == hi)
        {
            return null;
        }
        if (hi - lo == 1)
        {
            return Leaf(pieces[lo]);
        }
        int mid = (lo + hi) / 2;
        TracedNode? left = Build(pieces, lo, mid);
        TracedNode? right = Build(pieces, mid, hi);
        int weight = Length(left);
        TracedNode node = _nodes.Create(weight);
        node.SetLeft(left);
        node.SetRight(right);
        return node;
    }

    /// <summary>How many characters are under a node: its own value plus those of the nodes down its right side.</summary>
    private static int Length(TracedNode? node)
    {
        int total = 0;
        while (node is not null)
        {
            total += node.Value(); // a weight counts the left subtree, so only the right one is still to add
            node = node.Right;
        }
        return total;
    }

    /// <summary>The character at position i, counting from 0. The position must exist.</summary>
    public char Index(int i)
    {
        TracedNode node = _root!;
        _t.Set("i", i);
        _nodes.Pointer("cur", node);
        while (node.Left is not null)
        {
            int weight = node.Value();
            if (i < weight)
            {
                node = node.Left;
            }
            else
            {
                i -= weight; // skip the whole left subtree
                _t.Set("i", i);
                node = node.Right!;
            }
            _nodes.Pointer("cur", node);
        }
        char letter = _text[node.Id][i];
        _nodes.Drop("cur");
        return letter;
    }

    /// <summary>Join a second rope, built from <c>pieces</c>, to the end of this one.</summary>
    public void Concat(List<string> pieces)
    {
        TracedNode? other = Build(pieces, 0, pieces.Count);
        if (other is not null)
        {
            _nodes.Pointer("tail", other);
            Join(other);
            _nodes.Drop("tail");
        }
    }

    /// <summary>Concatenate: one new root above this rope and the tree <c>other</c>. No text is copied.</summary>
    private void Join(TracedNode? other)
    {
        if (other is null)
        {
            return;
        }
        if (_root is null)
        {
            _root = other;
            _nodes.Pointer("root", _root);
            return;
        }
        int weight = Length(_root);
        TracedNode node = _nodes.Create(weight);
        _nodes.Pointer("root", node);
        node.SetLeft(_root);
        node.SetRight(other);
        _root = node;
    }

    /// <summary>Cut the rope after its first i characters. It keeps those; the rest is returned as a tree of its own.</summary>
    public TracedNode? Split(int i)
    {
        TracedNode? tail = Cut(i);
        if (tail is not null)
        {
            _nodes.Pointer("tail", tail);
        }
        return tail;
    }

    /// <summary>Throw away a tree that <see cref="Split"/> returned.</summary>
    public void Discard(TracedNode? tail)
    {
        if (tail is not null)
        {
            _nodes.Drop("tail");
            Release(tail);
        }
    }

    /// <summary>Split, without showing where the second tree is.</summary>
    private TracedNode? Cut(int i)
    {
        (TracedNode? first, TracedNode? second) = SplitUnder(_root, i);
        if (first != _root)
        {
            _root = first;
            _nodes.Pointer("root", _root);
        }
        return second;
    }

    /// <summary>Cut the tree under <c>node</c> after its first i characters: (the part before, the part after).</summary>
    private (TracedNode? First, TracedNode? Second) SplitUnder(TracedNode? node, int i)
    {
        if (node is null || i == 0)
        {
            return (null, node);
        }
        if (node.Left is null)
        {
            string piece = _text[node.Id];
            if (i == piece.Length)
            {
                return (node, null);
            }
            // The cut falls inside this piece: two shorter leaves replace it.
            TracedNode before = Leaf(piece[..i]);
            TracedNode after = Leaf(piece[i..]);
            _nodes.Free(node);
            return (before, after);
        }
        int weight = node.Value();
        if (i < weight)
        {
            // The cut is in the left subtree: this node keeps what is after the cut.
            (TracedNode? first, TracedNode? second) = SplitUnder(node.Left, i);
            if (node.Left != second)
            {
                node.SetLeft(second);
            }
            node.SetValue(weight - i);
            return (first, node);
        }
        else if (i == weight)
        {
            // The cut falls exactly between the two subtrees: this node is not needed any more.
            TracedNode? first = node.Left;
            TracedNode? second = node.Right;
            _nodes.Free(node);
            return (first, second);
        }
        else
        {
            // The cut is in the right subtree: this node keeps what is before the cut.
            (TracedNode? first, TracedNode? second) = SplitUnder(node.Right, i - weight);
            if (second is not null && node.Right != first)
            {
                node.SetRight(first);
            }
            return (node, second);
        }
    }

    /// <summary>Put a piece of text, not empty, in before position i: one split and two concatenations.</summary>
    public void Insert(int i, string piece)
    {
        TracedNode? tail = Split(i);
        TracedNode leaf = Leaf(piece);
        Join(leaf);
        if (tail is not null)
        {
            Join(tail);
            _nodes.Drop("tail");
        }
    }

    /// <summary>Remove the characters from position i up to but not including j: two splits and one concatenation.</summary>
    public void Delete(int i, int j)
    {
        TracedNode? tail = Split(j);
        TracedNode? middle = Cut(i);
        Release(middle);
        if (tail is not null)
        {
            Join(tail);
            _nodes.Drop("tail");
        }
    }

    /// <summary>Free every node of a tree that has been cut off.</summary>
    private void Release(TracedNode? node)
    {
        if (node is null)
        {
            return;
        }
        Release(node.Left);
        Release(node.Right);
        _nodes.Free(node);
    }

    /// <summary>The text under a node, read off its leaves from left to right. Untraced.</summary>
    public string StringUnder(TracedNode? node)
    {
        if (node is null)
        {
            return "";
        }
        if (node.Left is null)
        {
            return _text[node.Id];
        }
        return StringUnder(node.Left) + StringUnder(node.Right);
    }

    /// <summary>The whole text. Untraced.</summary>
    public override string ToString() => StringUnder(_root);

    private static List<string> StringsOf(JsonElement list) =>
        [.. list.EnumerateArray().Select(item => item.GetString()!)];

    public static void Run(JsonElement input, Tracer t)
    {
        var rope = new Rope(t, StringsOf(input.GetProperty("pieces")));
        t.Set("text", rope.ToString());
        TracedNode? cutOff = null; // what the last split cut off: shown until the next operation
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            rope.Discard(cutOff);
            cutOff = null;
            if (name == "index")
            {
                int i = operation[1].GetInt32();
                char letter = rope.Index(i);
                t.Note($"Character {i} is \"{letter}\"");
            }
            else if (name == "concat")
            {
                rope.Concat(StringsOf(operation[1]));
                t.Set("text", rope.ToString());
            }
            else if (name == "split")
            {
                int i = operation[1].GetInt32();
                cutOff = rope.Split(i);
                t.Set("text", rope.ToString());
                t.Note($"Split after {i} characters: \"{rope}\" and \"{rope.StringUnder(cutOff)}\"");
            }
            else if (name == "insert")
            {
                int i = operation[1].GetInt32();
                string piece = operation[2].GetString()!;
                t.Note($"Insert \"{piece}\" before character {i}: split there, then join on the piece and the rest");
                rope.Insert(i, piece);
                t.Set("text", rope.ToString());
            }
            else if (name == "delete")
            {
                int i = operation[1].GetInt32();
                int j = operation[2].GetInt32();
                t.Note($"Delete characters {i} up to {j}: split at both ends, then join the outer parts");
                rope.Delete(i, j);
                t.Set("text", rope.ToString());
            }
        }
    }
}
