// A Cartesian tree: a heap by value whose in-order walk gives back the array, built in O(n) with a stack.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// The Cartesian tree of an array of integers.
/// The root holds the smallest value. The values to its left in the array form its left
/// subtree and those to its right its right subtree, built the same way. So the tree is a
/// min-heap by value and, by position, a search tree: an in-order walk reads the array.
/// Node i stands for position i (nodes are created in order, so a node's id is its position).
/// </summary>
public sealed class CartesianTree
{
    private readonly Tracer _t;
    private readonly TracedArray _values;
    private readonly TracedNodes _nodes;
    private readonly TracedStack _stack;
    private readonly List<TracedNode> _at = []; // the node for each position
    private readonly List<TracedNode> _marked = []; // nodes the last query marked
    private TracedNode? _root;

    public CartesianTree(Tracer t, int[] values)
    {
        _t = t;
        _values = t.Array("values", values);
        _nodes = t.Nodes("tree", "tree");
        _stack = t.Stack("stack");
        t.Legend("frontier", "On the stack");
        Build();
    }

    public TracedNode? Root => _root;

    /// <summary>Add the values from left to right. The stack holds the right spine: the nodes that can still gain a right child.</summary>
    private void Build()
    {
        for (int i = 0; i < _values.Length; i++)
        {
            _values.Pointer("i", i);
            TracedNode node = _nodes.Create(_values.Get(i));
            _at.Add(node);
            // Every spine node with a larger value belongs below the new node: pop them.
            int last = -1; // the last position popped: the top of the new node's left subtree
            while (!_stack.IsEmpty && _values.Less(i, _stack.Top))
            {
                last = _stack.Pop();
                _at[last].Mark("done"); // off the spine: its subtree is final
            }
            if (_stack.IsEmpty)
            {
                _root = node; // smaller than everything so far
                _nodes.Pointer("root", node);
            }
            else
            {
                _at[_stack.Top].SetRight(node);
            }
            if (last >= 0)
            {
                node.SetLeft(_at[last]);
            }
            _stack.Push(i);
            node.Mark("frontier");
        }
        _values.Pointer("i", -1);
        _t.Note("Every value is in. The nodes left on the stack are the right spine, from the root down");
        while (!_stack.IsEmpty)
        {
            int position = _stack.Pop();
            _at[position].Mark("done");
        }
    }

    /// <summary>The minimum of values[lo..hi]. It is the first node on the way down from the root whose position lies in the range.</summary>
    public int RangeMin(int lo, int hi)
    {
        foreach (TracedNode marked in _marked)
        {
            marked.Mark("done");
        }
        _marked.Clear();
        _values.Range("query", lo, hi);
        TracedNode node = _root!;
        int position = node.Id;
        while (position < lo || position > hi)
        {
            _nodes.Pointer("cur", node);
            node.Mark("rejected");
            _marked.Add(node);
            node = position < lo ? node.Right! : node.Left!; // the whole range lies on one side
            position = node.Id;
        }
        _nodes.Pointer("cur", node);
        int smallest = node.Value();
        node.Mark("path");
        _marked.Add(node);
        _t.Set("min", smallest);
        _nodes.Drop("cur");
        return smallest;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var tree = new CartesianTree(t, values);
        foreach (JsonElement query in input.GetProperty("queries").EnumerateArray())
        {
            tree.RangeMin(query[0].GetInt32(), query[1].GetInt32());
        }
    }
}
