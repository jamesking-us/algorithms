// A persistent segment tree: each point update makes a new version by copying one path of nodes, and every old version can still be queried.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Range sums over every version of an array of integers.
/// A node stands for a stretch values[lo..hi] and holds its sum. Nodes are never changed
/// once they are finished. An update copies the nodes on the path from a version's root
/// down to the changed leaf, about log n of them; each copy links to one new child and
/// to one old child that the two versions share. A version is nothing but its root.
/// </summary>
public sealed class PersistentSegmentTree
{
    private readonly Tracer _t;
    private readonly int _n;
    private readonly TracedArray _values;
    private readonly TracedNodes _nodes;
    private readonly List<TracedNode> _roots = []; // the root of each version
    private readonly List<TracedNode> _marked = []; // nodes the last operation marked

    public PersistentSegmentTree(Tracer t, int[] values)
    {
        _t = t;
        _n = values.Length;
        _values = t.Array("values", values);
        _nodes = t.Nodes("tree", "tree");
        t.Legend("frontier", "New copy");
        t.Legend("tree", "Shared");
        t.Note("Build version 0: each node gets the sum of its stretch, from its two children");
        AddVersion(Build(0, _n - 1));
        t.Note("The values show version 0. A new version writes nothing here: only new nodes");
    }

    /// <summary>The subtree for values[lo..hi].</summary>
    private TracedNode Build(int lo, int hi)
    {
        if (lo == hi)
        {
            return _nodes.Create(_values.Get(lo));
        }
        TracedNode node = _nodes.Create(0);
        int mid = (lo + hi) / 2;
        TracedNode left = Build(lo, mid);
        node.SetLeft(left);
        TracedNode right = Build(mid + 1, hi);
        node.SetRight(right);
        int leftSum = left.Value();
        int rightSum = right.Value();
        node.SetValue(leftSum + rightSum);
        return node;
    }

    /// <summary>A new version: <c>version</c> with values[index] set to <c>value</c>. Returns its number.</summary>
    public int Update(int version, int index, int value)
    {
        ClearMarks();
        _values.Range("query", 0, -1);
        _t.Note($"Version {_roots.Count}: version {version} with position {index} set to {value}");
        TracedNode root = Update(_roots[version], 0, _n - 1, index, value);
        AddVersion(root);
        return _roots.Count - 1;
    }

    /// <summary>A copy of the old subtree for values[lo..hi] with values[index] changed. Only the path is copied.</summary>
    private TracedNode Update(TracedNode old, int lo, int hi, int index, int value)
    {
        ShowSpan(lo, hi);
        if (lo == hi)
        {
            TracedNode leaf = _nodes.Create(value);
            Mark(leaf, "frontier");
            return leaf;
        }
        TracedNode copy = _nodes.Create(old.Value()); // the same sum for now, and soon the same children but one
        Mark(copy, "frontier");
        int mid = (lo + hi) / 2;
        if (index <= mid)
        {
            TracedNode shared = old.Right!;
            copy.SetRight(shared);
            Mark(shared, "tree");
            TracedNode changed = Update(old.Left!, lo, mid, index, value);
            copy.SetLeft(changed);
        }
        else
        {
            TracedNode shared = old.Left!;
            copy.SetLeft(shared);
            Mark(shared, "tree");
            TracedNode changed = Update(old.Right!, mid + 1, hi, index, value);
            copy.SetRight(changed);
        }
        ShowSpan(lo, hi);
        int leftSum = copy.Left!.Value();
        int rightSum = copy.Right!.Value();
        copy.SetValue(leftSum + rightSum);
        return copy;
    }

    /// <summary>The sum of values[lo..hi] in the given version, both ends included.</summary>
    public int RangeSum(int version, int lo, int hi)
    {
        ClearMarks();
        _values.Range("query", lo, hi);
        _t.Note($"Sum positions {lo} to {hi} in version {version}, starting from its root");
        int total = Sum(_roots[version], 0, _n - 1, lo, hi);
        _t.Set("sum", total);
        return total;
    }

    private int Sum(TracedNode node, int nodeLo, int nodeHi, int lo, int hi)
    {
        ShowSpan(nodeLo, nodeHi);
        if (hi < nodeLo || nodeHi < lo)
        {
            Mark(node, "rejected"); // no overlap
            return 0;
        }
        if (lo <= nodeLo && nodeHi <= hi)
        {
            Mark(node, "path"); // entirely inside: its sum is used whole
            return node.Value();
        }
        Mark(node, "active");
        int mid = (nodeLo + nodeHi) / 2;
        int left = Sum(node.Left!, nodeLo, mid, lo, hi);
        int right = Sum(node.Right!, mid + 1, nodeHi, lo, hi);
        return left + right;
    }

    private void AddVersion(TracedNode root)
    {
        _nodes.Pointer($"v{_roots.Count}", root);
        _roots.Add(root);
    }

    /// <summary>Show which of the positions a tree node stands for.</summary>
    private void ShowSpan(int nodeLo, int nodeHi) => _values.Range("node", nodeLo, nodeHi);

    private void Mark(TracedNode node, string state)
    {
        node.Mark(state);
        _marked.Add(node);
    }

    private void ClearMarks()
    {
        foreach (TracedNode node in _marked)
        {
            node.Mark("idle");
        }
        _marked.Clear();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var tree = new PersistentSegmentTree(t, values);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            int a = operation[1].GetInt32();
            int b = operation[2].GetInt32();
            int c = operation[3].GetInt32();
            switch (name)
            {
                case "update":
                    tree.Update(a, b, c);
                    break;
                case "sum":
                    tree.RangeSum(a, b, c);
                    break;
            }
        }
    }
}
