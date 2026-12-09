// A skew heap: a self-adjusting min-heap that merges along right spines and always swaps children.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A min-heap of integers as a heap-ordered binary tree, with no balance information at all.
///
/// Merge walks down the right spines of the two heaps, as a leftist heap does, but instead of
/// checking which side is shorter it swaps the children of every node on the way. A long
/// right spine can appear, but merging along it swaps it over to the left, so a run of
/// operations costs O(log n) each on average. On screen, each right subtree is cut off while
/// it is merged, so the heaps waiting to be merged stand apart.
/// </summary>
/// <param name="name">Labels the numbers shown.</param>
/// <param name="pointer">Labels the tag on the root.</param>
public sealed class SkewHeap(Tracer t, TracedNodes nodes, string name, string pointer)
{
    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = nodes;
    private readonly string _name = name;
    private readonly string _pointer = pointer;
    private TracedNode? _root;
    private int _size;

    /// <summary>Merge two heaps: the smaller root stays on top, its right subtree merges with the other heap, and the children swap.</summary>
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
            a.SetRight(null);  // cut the right subtree off: it merges with b
        }
        TracedNode? merged = Merge(rest, b);
        TracedNode? left = a.Left;
        a.SetLeft(merged);  // swap the children: the merged heap goes on the left,
        if (left is not null)
        {
            a.SetRight(left);  // and the old left subtree moves right
        }
        _t.Exit();
        return a;
    }

    /// <summary>A new key is a heap of one node: merge it in.</summary>
    public void Insert(int key)
    {
        TracedNode node = _nodes.Create(key);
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
    public void Union(SkewHeap other)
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
        var heap = new SkewHeap(t, nodes, two ? "H1" : "H", "root");
        foreach (JsonElement key in input.GetProperty("first").EnumerateArray())
        {
            heap.Insert(key.GetInt32());
        }
        var other = new SkewHeap(t, nodes, "H2", "H2");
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
