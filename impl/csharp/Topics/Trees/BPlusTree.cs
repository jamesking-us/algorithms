// A B+ tree: every key lives in a leaf, the nodes above only steer, and the leaves are linked in order.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Keys in a B+ tree of a given order: the most children an internal node may have.
/// A leaf holds at most <c>order - 1</c> keys and a link to the next leaf on its right. An
/// internal node holds at most <c>order - 1</c> separators and one more child than separators:
/// child <c>i</c> holds the keys from separator <c>i - 1</c> up to, but not including, separator <c>i</c>.
/// Every key is in a leaf, and every leaf is at the same depth.
/// </summary>
public sealed class BPlusTree(Tracer t, int order)
{
    private readonly Tracer _t = t;
    private readonly int _order = order;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private readonly List<TracedNode> _scanned = [];  // leaves still marked by the last range scan
    private TracedNode? _root;

    public TracedNode? Root => _root;

    /// <summary>The child of an internal node to follow for <c>key</c>: one past the last separator that is not greater.</summary>
    private static int ChildFor(TracedNode node, int key)
    {
        int i = 0;
        while (i < node.KeyCount && key >= node.Key(i))
        {
            i++;
        }
        return i;
    }

    /// <summary>The position in a leaf of the first key that is not less than <c>key</c>.</summary>
    private static int Position(TracedNode leaf, int key)
    {
        int i = 0;
        while (i < leaf.KeyCount && leaf.Key(i) < key)
        {
            i++;
        }
        return i;
    }

    /// <summary>Is the key in the tree? The search always goes down to a leaf.</summary>
    public bool Contains(int key)
    {
        ClearScan();
        if (_root is null)
        {
            return false;
        }
        TracedNode node = _root;
        _nodes.Pointer("cur", node);
        int i;
        while (node.ChildCount > 0)
        {
            i = ChildFor(node, key);
            if (i > 0 && node.PeekKey(i - 1) == key)
            {
                _t.Note($"{key} is here only as a signpost: if the key is stored, it is in a leaf below, to the right");
            }
            node = node.ChildAt(i);
            _nodes.Pointer("cur", node);
        }
        i = Position(node, key);
        bool found = i < node.KeyCount && node.PeekKey(i) == key;
        _nodes.Drop("cur");
        return found;
    }

    /// <summary>Add a key to the leaf where it belongs, then split any node left too full. False if it was there.</summary>
    public bool Insert(int key)
    {
        ClearScan();
        if (_root is null)
        {
            _root = _nodes.CreateKeys([key]);
            _nodes.Pointer("root", _root);
            return true;
        }
        // Walk down to a leaf, remembering each node passed and the child taken from it.
        var path = new List<TracedNode>();
        var slots = new List<int>();
        TracedNode node = _root;
        _nodes.Pointer("cur", node);
        int i;
        while (node.ChildCount > 0)
        {
            i = ChildFor(node, key);
            path.Add(node);
            slots.Add(i);
            node = node.ChildAt(i);
            _nodes.Pointer("cur", node);
        }
        i = Position(node, key);
        if (i < node.KeyCount && node.PeekKey(i) == key)
        {
            _nodes.Drop("cur");
            return false;
        }
        List<int> keys = node.Keys();
        keys.Insert(i, key);
        node.SetKeys(keys);
        _nodes.Drop("cur");

        // A node with `order` keys has one too many. Splitting it adds a separator to the node above.
        if (node.KeyCount == _order)
        {
            node = SplitLeaf(node, path, slots);
            while (node.KeyCount == _order)
            {
                node = SplitInternal(node, path, slots);
            }
        }
        return true;
    }

    /// <summary>Move the upper half of a leaf to a new leaf and COPY its first key up. Returns the node above.</summary>
    private TracedNode SplitLeaf(TracedNode leaf, List<TracedNode> path, List<int> slots)
    {
        List<int> keys = leaf.Keys();
        int middle = _order / 2;
        _t.Note($"{_order} keys are one too many for a leaf: {keys[middle]} and the keys after it move to a new leaf, "
            + $"and a copy of {keys[middle]} goes up as the separator");
        TracedNode right = _nodes.CreateKeys(keys.Skip(middle));
        TracedNode above = AddAbove(leaf, keys[middle], right, path, slots);
        if (leaf.Next is not null)
        {
            right.SetNext(leaf.Next);
        }
        leaf.SetNext(right);  // the new leaf takes its place in the chain
        leaf.SetKeys(keys.Take(middle));
        return above;
    }

    /// <summary>MOVE the middle separator of an internal node up and those after it to a new node. Returns the node above.</summary>
    private TracedNode SplitInternal(TracedNode node, List<TracedNode> path, List<int> slots)
    {
        List<int> keys = node.Keys();
        List<TracedNode> children = node.Children();
        int middle = _order / 2;
        _t.Note($"{_order} separators are one too many: {keys[middle]} moves up, "
            + "and the separators after it move to a new node");
        TracedNode right = _nodes.CreateKeys(keys.Skip(middle + 1));
        TracedNode above = AddAbove(node, keys[middle], right, path, slots);
        right.SetChildren(children.Skip(middle + 1));
        node.SetChildren(children.Take(middle + 1));
        node.SetKeys(keys.Take(middle));
        return above;
    }

    /// <summary>Put the separator and the new node <c>right</c> into the parent of <c>node</c>, just after it. Returns the parent.</summary>
    private TracedNode AddAbove(TracedNode node, int separator, TracedNode right, List<TracedNode> path, List<int> slots)
    {
        TracedNode above;
        if (path.Count == 0)
        {
            // The root itself was split: the tree grows a level, at the top.
            above = _nodes.CreateKeys([separator]);
            above.SetChildren([node, right]);
            _root = above;
            _nodes.Pointer("root", _root);
            return above;
        }
        above = path[^1];
        path.RemoveAt(path.Count - 1);
        int slot = slots[^1];
        slots.RemoveAt(slots.Count - 1);
        List<int> aboveKeys = above.Keys();
        aboveKeys.Insert(slot, separator);
        above.SetKeys(aboveKeys);
        List<TracedNode> aboveChildren = above.Children();
        aboveChildren.Insert(slot + 1, right);
        above.SetChildren(aboveChildren);
        return above;
    }

    /// <summary>Append every key from <c>low</c> to <c>high</c> inclusive to <c>found</c>, in increasing order.</summary>
    public void RangeScan(int low, int high, TracedList found)
    {
        ClearScan();
        if (_root is null)
        {
            return;
        }
        _t.Note($"Keys from {low} to {high}: walk down once, to the leaf where {low} would be");
        TracedNode leaf = _root;
        _nodes.Pointer("cur", leaf);
        while (leaf.ChildCount > 0)
        {
            leaf = leaf.ChildAt(ChildFor(leaf, low));
            _nodes.Pointer("cur", leaf);
        }
        _t.Note($"Now read along the leaves, following their links, until a key is greater than {high}");
        bool past = false;
        while (true)
        {
            int i = 0;
            while (i < leaf.KeyCount && !past)
            {
                int key = leaf.Key(i);
                if (key > high)
                {
                    past = true;
                }
                else if (key >= low)
                {
                    found.Append(key);
                }
                i++;
            }
            leaf.Mark("visited");
            _scanned.Add(leaf);
            if (past || leaf.Next is null)
            {
                break;
            }
            leaf = leaf.Next;
            _nodes.Pointer("cur", leaf);
        }
        _nodes.Drop("cur");
    }

    /// <summary>Remove the marks the last range scan left on the leaves it read.</summary>
    private void ClearScan()
    {
        foreach (TracedNode leaf in _scanned)
        {
            leaf.Mark("idle");
        }
        _scanned.Clear();
    }

    /// <summary>The leftmost leaf, untraced.</summary>
    public TracedNode? FirstLeaf()
    {
        TracedNode? node = _root;
        while (node is not null && node.ChildCount > 0)
        {
            node = node.ChildAt(0);
        }
        return node;
    }

    /// <summary>The keys in increasing order, read along the chain of leaves, untraced.</summary>
    public List<int> ToList()
    {
        var keys = new List<int>();
        for (TracedNode? leaf = FirstLeaf(); leaf is not null; leaf = leaf.Next)
        {
            keys.AddRange(leaf.Keys());
        }
        return keys;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int order = input.GetProperty("order").GetInt32();
        var tree = new BPlusTree(t, order);
        t.Set("order", order);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            int first = operation[1].GetInt32();
            switch (name)
            {
                case "insert":
                    tree.Insert(first);
                    break;
                case "contains":
                    tree.Contains(first);
                    break;
                case "range":
                    int last = operation[2].GetInt32();
                    TracedList found = t.List($"keys {first}..{last}");
                    tree.RangeScan(first, last, found);
                    break;
            }
        }
    }
}
