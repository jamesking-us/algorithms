// A segment tree: the sums of a hierarchy of ranges, so that any range can be summed, or a value changed, in O(log n).
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Range sums over an array of integers, with point updates.
/// The tree is stored in an array: the root is tree[0] and the children of tree[i] are
/// tree[2i+1] and tree[2i+2]. The last `leaves` cells are the leaves, and leaf k is values[k].
/// </summary>
public sealed class SegmentTree
{
    private readonly Tracer _t;
    private readonly int _n;
    private readonly int _leaves;
    private readonly TracedArray _tree;
    private readonly TracedArray _values;
    private readonly List<int> _marked = []; // tree nodes the last operation marked
    private bool _queryShown;

    public SegmentTree(Tracer t, int[] values)
    {
        _t = t;
        _n = values.Length;
        _leaves = 1;
        while (_leaves < _n)
        {
            _leaves *= 2; // a power of two, so that all the leaves are on the bottom level
        }
        _tree = t.Array("tree", new int[2 * _leaves - 1], "heap");
        _values = t.Array("values", values);
        Build();
    }

    /// <summary>Copy the values into the leaves, then give every parent the sum of its two children.</summary>
    private void Build()
    {
        _t.Note("Build: copy the values into the leaves");
        int firstLeaf = _leaves - 1;
        for (int k = 0; k < _n; k++)
        {
            _tree.Set(firstLeaf + k, _values.Get(k));
        }
        _t.Note("Then every parent, from the last one back to the root, gets the sum of its two children");
        for (int node = firstLeaf - 1; node >= 0; node--)
        {
            int left = _tree.Get(2 * node + 1);
            int right = _tree.Get(2 * node + 2);
            _tree.Set(node, left + right);
        }
    }

    /// <summary>The sum of values[lo..hi], both ends included.</summary>
    public int RangeSum(int lo, int hi)
    {
        ClearMarks();
        _values.Range("query", lo, hi);
        _queryShown = true;
        int total = Sum(0, 0, _leaves - 1, lo, hi);
        _t.Set("sum", total);
        return total;
    }

    /// <summary>
    /// The sum of the part of values[lo..hi] that lies under a node. The node stands for values[nodeLo..nodeHi].
    /// </summary>
    private int Sum(int node, int nodeLo, int nodeHi, int lo, int hi)
    {
        ShowSpan(nodeLo, nodeHi);
        if (hi < nodeLo || nodeHi < lo)
        {
            Mark(node, "rejected"); // no overlap: nothing under this node is wanted
            return 0;
        }
        if (lo <= nodeLo && nodeHi <= hi)
        {
            Mark(node, "path"); // entirely inside the query: its sum is used whole
            return _tree.Get(node);
        }
        Mark(node, "active"); // partly inside: ask both children
        int mid = (nodeLo + nodeHi) / 2;
        int left = Sum(2 * node + 1, nodeLo, mid, lo, hi);
        int right = Sum(2 * node + 2, mid + 1, nodeHi, lo, hi);
        return left + right;
    }

    /// <summary>Set values[index] and repair the sums on the path from its leaf up to the root.</summary>
    public void Update(int index, int value)
    {
        ClearMarks();
        if (_queryShown)
        {
            _values.Range("query", 0, -1);
            _queryShown = false;
        }
        _values.Set(index, value);
        int node = _leaves - 1 + index;
        int width = 1; // how many values the node stands for
        ShowSpan(index, index);
        Mark(node, "active");
        _tree.Set(node, value);
        while (node > 0)
        {
            node = (node - 1) / 2;
            width *= 2;
            int nodeLo = index - index % width;
            ShowSpan(nodeLo, nodeLo + width - 1);
            Mark(node, "active");
            int left = _tree.Get(2 * node + 1);
            int right = _tree.Get(2 * node + 2);
            _tree.Set(node, left + right);
        }
    }

    /// <summary>Show which of the values a tree node stands for.</summary>
    private void ShowSpan(int nodeLo, int nodeHi) => _values.Range("node", nodeLo, Math.Min(nodeHi, _n - 1));

    private void Mark(int node, string state)
    {
        _tree.Mark(node, state);
        _marked.Add(node);
    }

    /// <summary>Remove the marks the previous operation left on the tree.</summary>
    private void ClearMarks()
    {
        foreach (int node in _marked)
        {
            _tree.Mark(node, "idle");
        }
        _marked.Clear();
    }

    /// <summary>The values, untraced.</summary>
    public int[] ToArray() => _values.ToArray();

    private static void Apply(SegmentTree tree, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "range_sum":
                tree.RangeSum(operation[1].GetInt32(), operation[2].GetInt32());
                break;
            case "update":
                tree.Update(operation[1].GetInt32(), operation[2].GetInt32());
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var tree = new SegmentTree(t, values);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(tree, operation);
        }
    }
}
