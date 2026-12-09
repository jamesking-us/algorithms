// A segment tree with lazy propagation: add a number to every value in a range, or sum any range, in O(log n).
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Range sums over an array of integers, with range additions.
/// Each node stands for a stretch values[lo..hi] and holds its sum. A node above the leaves
/// may also hold a pending addition, its tag (shown beside it): an amount already added to
/// every value of the stretch, and so to the node's sum, but not yet to the sums below it.
/// Before anything goes below a tagged node, the tag is pushed down to its two children.
/// </summary>
public sealed class LazySegmentTree
{
    private readonly Tracer _t;
    private readonly int _n;
    private readonly TracedArray _values;
    private readonly TracedNodes _nodes;
    private readonly List<int> _pending = []; // the tag of each node, by node id
    private readonly List<TracedNode> _marked = []; // nodes the last operation marked
    private readonly TracedNode _root;

    public LazySegmentTree(Tracer t, int[] values)
    {
        _t = t;
        _n = values.Length;
        _values = t.Array("values", values);
        _nodes = t.Nodes("tree", "tree");
        t.Note("Build: each node gets the sum of its stretch, from its two children");
        _root = Build(0, _n - 1);
        _nodes.Pointer("root", _root);
        t.Note("From here on, values keeps the starting values: additions are recorded only in the tree");
    }

    /// <summary>The subtree for values[lo..hi].</summary>
    private TracedNode Build(int lo, int hi)
    {
        if (lo == hi)
        {
            return Create(_values.Get(lo));
        }
        TracedNode node = Create(0);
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

    /// <summary>Add delta to every one of values[lo..hi].</summary>
    public void RangeAdd(int lo, int hi, int delta)
    {
        Start(lo, hi);
        _t.Note($"Add {delta} to every value from {lo} to {hi}");
        Add(_root, 0, _n - 1, lo, hi, delta);
    }

    private void Add(TracedNode node, int nodeLo, int nodeHi, int lo, int hi, int delta)
    {
        ShowSpan(nodeLo, nodeHi);
        if (hi < nodeLo || nodeHi < lo)
        {
            Mark(node, "rejected"); // no overlap: nothing here changes
            return;
        }
        if (lo <= nodeLo && nodeHi <= hi)
        {
            Mark(node, "path"); // entirely inside: change the sum, leave a tag for the children, stop
            Apply(node, nodeLo, nodeHi, delta);
            return;
        }
        Mark(node, "active"); // partly inside: the children must be right before they are changed
        PushDown(node, nodeLo, nodeHi);
        int mid = (nodeLo + nodeHi) / 2;
        Add(node.Left!, nodeLo, mid, lo, hi, delta);
        Add(node.Right!, mid + 1, nodeHi, lo, hi, delta);
        int leftSum = node.Left!.Value();
        int rightSum = node.Right!.Value();
        node.SetValue(leftSum + rightSum);
    }

    /// <summary>The sum of values[lo..hi], both ends included, with every addition so far.</summary>
    public int RangeSum(int lo, int hi)
    {
        Start(lo, hi);
        int total = Sum(_root, 0, _n - 1, lo, hi);
        _t.Set("sum", total);
        return total;
    }

    private int Sum(TracedNode node, int nodeLo, int nodeHi, int lo, int hi)
    {
        ShowSpan(nodeLo, nodeHi);
        if (hi < nodeLo || nodeHi < lo)
        {
            Mark(node, "rejected");
            return 0;
        }
        if (lo <= nodeLo && nodeHi <= hi)
        {
            Mark(node, "path"); // its sum already includes its own tag and every tag above it
            return node.Value();
        }
        Mark(node, "active");
        PushDown(node, nodeLo, nodeHi);
        int mid = (nodeLo + nodeHi) / 2;
        int left = Sum(node.Left!, nodeLo, mid, lo, hi);
        int right = Sum(node.Right!, mid + 1, nodeHi, lo, hi);
        return left + right;
    }

    /// <summary>Add delta to every value under the node: its sum grows by delta per value, and the children are owed delta.</summary>
    private void Apply(TracedNode node, int nodeLo, int nodeHi, int delta)
    {
        int old = node.Value();
        node.SetValue(old + delta * (nodeHi - nodeLo + 1));
        if (nodeLo < nodeHi)
        {
            SetPending(node, _pending[node.Id] + delta);
        }
    }

    /// <summary>Hand the node's tag to its two children, so that their sums are right.</summary>
    private void PushDown(TracedNode node, int nodeLo, int nodeHi)
    {
        int tag = _pending[node.Id];
        if (tag == 0)
        {
            return;
        }
        _t.Note($"Push the tag {TagText(tag)} down to both children before going below");
        int mid = (nodeLo + nodeHi) / 2;
        Apply(node.Left!, nodeLo, mid, tag);
        Apply(node.Right!, mid + 1, nodeHi, tag);
        SetPending(node, 0);
    }

    private void SetPending(TracedNode node, int tag)
    {
        _pending[node.Id] = tag;
        node.Note(TagText(tag));
    }

    /// <summary>+3 or -2, or nothing for no tag.</summary>
    private static string TagText(int tag)
    {
        if (tag == 0)
        {
            return "";
        }
        return tag > 0 ? $"+{tag}" : tag.ToString();
    }

    private TracedNode Create(int value)
    {
        _pending.Add(0);
        return _nodes.Create(value);
    }

    /// <summary>Clear the previous operation's marks and show the new range.</summary>
    private void Start(int lo, int hi)
    {
        foreach (TracedNode node in _marked)
        {
            node.Mark("idle");
        }
        _marked.Clear();
        _values.Range("query", lo, hi);
    }

    /// <summary>Show which of the values a tree node stands for.</summary>
    private void ShowSpan(int nodeLo, int nodeHi) => _values.Range("node", nodeLo, nodeHi);

    private void Mark(TracedNode node, string state)
    {
        node.Mark(state);
        _marked.Add(node);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var tree = new LazySegmentTree(t, values);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            int lo = operation[1].GetInt32();
            int hi = operation[2].GetInt32();
            switch (name)
            {
                case "add":
                    tree.RangeAdd(lo, hi, operation[3].GetInt32());
                    break;
                case "sum":
                    tree.RangeSum(lo, hi);
                    break;
            }
        }
    }
}
