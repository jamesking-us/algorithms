// A leftist heap: a min-heap as a binary tree whose right spine is kept short, so that two heaps merge quickly.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A min-heap of integers as a heap-ordered binary tree that leans to the left.
///
/// The null path length of a node, npl, is the number of links on the shortest path from it
/// down to an empty place: 0 for a node with an empty side, and -1 for the empty tree itself.
/// In a leftist heap no node's left child has a smaller npl than its right child. So the
/// right spine is a shortest way down, and it has at most log2(n + 1) nodes. Every operation
/// is a merge, and a merge walks down the two right spines only. On screen, each right
/// subtree is cut off while it is merged, so the heaps waiting to be merged stand apart.
/// </summary>
/// <param name="npl">The null path length of each node, by node number, shared by heaps that may merge.</param>
/// <param name="name">Labels the numbers shown.</param>
/// <param name="pointer">Labels the tag on the root.</param>
public sealed class LeftistHeap(Tracer t, TracedNodes nodes, List<int> npl, string name, string pointer)
{
    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = nodes;
    private readonly List<int> _npl = npl;
    private readonly string _name = name;
    private readonly string _pointer = pointer;
    private TracedNode? _root;
    private int _size;

    private int NullPathLength(TracedNode? node) => node is null ? -1 : _npl[node.Id];

    /// <summary>Merge two heaps: the smaller root stays on top and its right subtree merges with the other heap.</summary>
    private TracedNode? Merge(TracedNode? a, TracedNode? b)
    {
        if (a is null)
        {
            return b;
        }
        if (b is null)
        {
            return a;
        }
        _t.Enter("merge", [("a", a.Peek()), ("b", b.Peek())]);
        int aKey = a.Value();
        int bKey = b.Value();
        if (bKey < aKey)
        {
            (a, b) = (b, a);  // a is the root with the smaller key
        }
        TracedNode? rest = a.Right;
        if (rest is not null)
        {
            a.SetRight(null);  // cut the right subtree off: it merges with b, and the result hangs here
        }
        TracedNode? merged = Merge(rest, b);
        if (NullPathLength(a.Left) < NullPathLength(merged))
        {
            _t.Note($"Under {a.Peek()} the merged heap has the larger npl: it goes on the left, and the left child moves right");
            TracedNode? left = a.Left;
            a.SetLeft(merged);
            if (left is not null)
            {
                a.SetRight(left);
            }
        }
        else
        {
            a.SetRight(merged);
        }
        int length = NullPathLength(a.Right) + 1;
        if (length != _npl[a.Id])
        {
            _npl[a.Id] = length;
            a.Note($"npl={length}");
        }
        _t.Exit();
        return a;
    }

    /// <summary>A new key is a heap of one node: merge it in.</summary>
    public void Insert(int key)
    {
        TracedNode node = _nodes.Create(key);
        _npl.Add(0);
        node.Note("npl=0");
        _root = Merge(_root, node);
        _size++;
        Show();
    }

    /// <summary>Remove the root, the smallest key, and merge its two subtrees.</summary>
    public int? ExtractMin()
    {
        if (_root is null)
        {
            _t.Note("The heap is empty: nothing to extract");
            return null;
        }
        TracedNode top = _root;
        int key = top.Peek();
        _t.Set("extracted", key);
        TracedNode? left = top.Left;
        TracedNode? right = top.Right;
        _nodes.Free(top);
        _root = Merge(left, right);
        _size--;
        Show();
        return key;
    }

    /// <summary>Take in every key of another heap, with one merge.</summary>
    public void Union(LeftistHeap other)
    {
        _t.Note($"Merge the two heaps, {_size} and {other._size} keys, along their right spines");
        _nodes.Drop(other._pointer);
        _root = Merge(_root, other._root);
        _size += other._size;
        other._root = null;
        other._size = 0;
        _t.Set($"size of {other._name}", null);
        _t.Set($"right spine of {other._name}", null);
        Show();
    }

    /// <summary>Point at the root, and show the size and the length of the right spine.</summary>
    private void Show()
    {
        _nodes.Pointer(_pointer, _root);
        int spine = 0;
        for (TracedNode? node = _root; node is not null; node = node.Right)
        {
            spine++;
        }
        _t.Set($"size of {_name}", _size);
        _t.Set($"right spine of {_name}", spine);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedNodes nodes = t.Nodes("heap", "tree");
        bool two = input.TryGetProperty("second", out JsonElement second);
        var npl = new List<int>();
        var heap = new LeftistHeap(t, nodes, npl, two ? "H1" : "H", "root");
        foreach (JsonElement key in input.GetProperty("first").EnumerateArray())
        {
            heap.Insert(key.GetInt32());
        }
        var other = new LeftistHeap(t, nodes, npl, "H2", "H2");
        if (two)
        {
            foreach (JsonElement key in second.EnumerateArray())
            {
                other.Insert(key.GetInt32());
            }
        }
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string? name = operation[0].GetString();
            if (name == "insert")
            {
                heap.Insert(operation[1].GetInt32());
            }
            else if (name == "extract_min")
            {
                heap.ExtractMin();
            }
            else if (name == "union" && two)
            {
                heap.Union(other);
            }
        }
    }
}
