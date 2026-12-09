// A B-tree: a search tree whose nodes hold several keys, kept shallow by splitting full nodes.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Keys in a B-tree of a given order: the most children a node may have.
/// A node holds at most <c>order - 1</c> keys in increasing order. A node that is not a leaf
/// has one more child than it has keys: child <c>i</c> holds the keys that lie between key
/// <c>i - 1</c> and key <c>i</c>. Every leaf is at the same depth.
/// </summary>
public sealed class BTree(Tracer t, int order)
{
    private readonly Tracer _t = t;
    private readonly int _order = order;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private TracedNode? _root;

    public TracedNode? Root => _root;

    /// <summary>The position in <c>node</c> of the first key that is not less than <c>key</c>.</summary>
    private static int Find(TracedNode node, int key)
    {
        int i = 0;
        while (i < node.KeyCount && node.Key(i) < key)
        {
            i++;
        }
        return i;
    }

    /// <summary>Is the key in the tree? One node on each level is read.</summary>
    public bool Contains(int key)
    {
        TracedNode? node = _root;
        bool found = false;
        while (node is not null && !found)
        {
            _nodes.Pointer("cur", node);
            int i = Find(node, key);
            if (i < node.KeyCount && node.PeekKey(i) == key)
            {
                found = true;
            }
            else if (node.ChildCount == 0)
            {
                node = null;
            }
            else
            {
                node = node.ChildAt(i);
            }
        }
        _nodes.Drop("cur");
        return found;
    }

    /// <summary>Add a key to the leaf where it belongs, then split any node left too full. False if it was there.</summary>
    public bool Insert(int key)
    {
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
        int i;
        while (true)
        {
            _nodes.Pointer("cur", node);
            i = Find(node, key);
            if (i < node.KeyCount && node.PeekKey(i) == key)
            {
                _nodes.Drop("cur");
                return false;
            }
            if (node.ChildCount == 0)
            {
                break;
            }
            path.Add(node);
            slots.Add(i);
            node = node.ChildAt(i);
        }
        List<int> keys = node.Keys();
        keys.Insert(i, key);
        node.SetKeys(keys);
        _nodes.Drop("cur");

        // A node with `order` keys has one too many: split it, which may fill the node above.
        while (node.KeyCount == _order)
        {
            node = Split(node, path, slots);
        }
        return true;
    }

    /// <summary>Move the middle key of <c>node</c> up and the keys after it to a new node. Returns the node above.</summary>
    private TracedNode Split(TracedNode node, List<TracedNode> path, List<int> slots)
    {
        List<int> keys = node.Keys();
        List<TracedNode> children = node.Children();
        int middle = (_order - 1) / 2;
        _t.Note($"{_order} keys are one too many: move {keys[middle]} up and split the rest around it");
        TracedNode right = _nodes.CreateKeys(keys.Skip(middle + 1));
        TracedNode above;
        if (path.Count == 0)
        {
            // The root itself was split: the tree grows a level, at the top.
            above = _nodes.CreateKeys([keys[middle]]);
            above.SetChildren([node, right]);
            _root = above;
            _nodes.Pointer("root", _root);
        }
        else
        {
            above = path[^1];
            path.RemoveAt(path.Count - 1);
            int slot = slots[^1];
            slots.RemoveAt(slots.Count - 1);
            List<int> aboveKeys = above.Keys();
            aboveKeys.Insert(slot, keys[middle]);
            above.SetKeys(aboveKeys);
            List<TracedNode> aboveChildren = above.Children();
            aboveChildren.Insert(slot + 1, right);
            above.SetChildren(aboveChildren);
        }
        if (children.Count > 0)
        {
            right.SetChildren(children.Skip(middle + 1));
            node.SetChildren(children.Take(middle + 1));
        }
        node.SetKeys(keys.Take(middle));
        return above;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int order = input.GetProperty("order").GetInt32();
        var tree = new BTree(t, order);
        t.Set("order", order);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string? name = operation[0].GetString();
            int key = operation[1].GetInt32();
            if (name == "insert")
            {
                tree.Insert(key);
            }
            else if (name == "contains")
            {
                tree.Contains(key);
            }
        }
    }
}
