// A 2-3 tree: a search tree of 2-nodes and 3-nodes whose leaves are all at the same depth.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Keys in a 2-3 tree.
///
/// A 2-node holds one key and, unless it is a leaf, two children; a 3-node holds two keys
/// and three children. Child i holds the keys between key i - 1 and key i. A new key goes
/// into a leaf. A leaf that then holds three keys is a 4-node, which is not allowed: it
/// splits into two 2-nodes and pushes its middle key up into its parent, which may split in
/// turn. Only a split of the root makes the tree taller, by one level at the top.
/// </summary>
public sealed class TwoThreeTree(Tracer t)
{
    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private TracedNode? _root;
    private int _height;

    /// <summary>The position in <c>node</c> of the first key that is not less than <c>key</c>: which child to follow.</summary>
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

    /// <summary>Add a key to the leaf where its search ends, then split any 4-node on the way back up. False if it was there.</summary>
    public bool Insert(int key)
    {
        if (_root is null)
        {
            _root = _nodes.CreateKeys([key]);
            _nodes.Pointer("root", _root);
            Grow();
            return true;
        }
        // Walk down to a leaf, remembering the nodes passed.
        var path = new List<TracedNode>();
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
            node = node.ChildAt(i);
        }
        List<int> keys = node.Keys();
        keys.Insert(i, key);
        node.SetKeys(keys);
        _nodes.Drop("cur");

        while (node.KeyCount == 3)
        {
            node = Split(node, path);
        }
        return true;
    }

    /// <summary>Split the 4-node <c>node</c> into two 2-nodes and push its middle key up. Returns the node above.</summary>
    private TracedNode Split(TracedNode node, List<TracedNode> path)
    {
        int small = node.PeekKey(0);
        int middle = node.PeekKey(1);
        int large = node.PeekKey(2);
        List<TracedNode> children = node.Children();
        _t.Note($"[{small}, {middle}, {large}] is a 4-node: push {middle} up, keep {small} and {large} as two 2-nodes");
        TracedNode right = _nodes.CreateKeys([large]);
        TracedNode above;
        if (path.Count == 0)
        {
            // The root itself split: a new root above it, and every leaf is one level deeper.
            above = _nodes.CreateKeys([middle]);
            above.SetChildren([node, right]);
            _root = above;
            _nodes.Pointer("root", _root);
            Grow();
        }
        else
        {
            above = path[^1];
            path.RemoveAt(path.Count - 1);
            List<TracedNode> aboveChildren = above.Children();
            int slot = aboveChildren.IndexOf(node);
            List<int> aboveKeys = above.Keys();
            aboveKeys.Insert(slot, middle);
            above.SetKeys(aboveKeys);
            aboveChildren.Insert(slot + 1, right);
            above.SetChildren(aboveChildren);
        }
        if (children.Count > 0)
        {
            right.SetChildren([children[2], children[3]]);
            node.SetChildren([children[0], children[1]]);
        }
        node.SetKeys([small]);
        return above;
    }

    private void Grow()
    {
        _height++;
        _t.Set("height", _height);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new TwoThreeTree(t);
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
