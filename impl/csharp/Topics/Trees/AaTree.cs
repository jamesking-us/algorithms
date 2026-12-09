// An AA tree: a balanced binary search tree that keeps a level in each node and repairs it with skew and split.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Keys in a binary search tree that obeys Andersson's level rules.
/// 1. A leaf has level 1.
/// 2. A left child has a level one less than its parent's.
/// 3. A right child has the same level as its parent or one less; a right grandchild has a
///    smaller level than its grandparent.
/// 4. A node above level 1 has two children.
///
/// A right child on its parent's level is a horizontal link: the two nodes together are a
/// 3-node of a 2-3 tree. Drawn red, such children make the tree a red-black tree in which
/// only right children may be red.
/// </summary>
public sealed class AaTree(Tracer t)
{
    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private readonly List<int> _level = [];  // the level of each node, by node id
    private readonly List<bool> _red = [];   // how each node is painted, by node id
    private TracedNode? _root;

    /// <summary>An empty place is level 0.</summary>
    private int LevelOf(TracedNode? node) => node is null ? 0 : _level[node.Id];

    /// <summary>Add a key as a new leaf, then skew and split every node on the way back up. False if it was there.</summary>
    public bool Insert(int key)
    {
        int count = _level.Count;
        TracedNode top = InsertAt(_root, key);
        _nodes.Drop("cur");
        if (top != _root)
        {
            _root = top;
            _nodes.Pointer("root", _root);
        }
        Paint(_root, 0);
        return _level.Count > count;
    }

    /// <summary>Insert into the subtree under <c>node</c>, and return the node now at the top of that subtree.</summary>
    private TracedNode InsertAt(TracedNode? node, int key)
    {
        if (node is null)
        {
            return Create(key);
        }
        _nodes.Pointer("cur", node);
        int here = node.Value();
        if (key == here)
        {
            return node;
        }
        if (key < here)
        {
            TracedNode child = InsertAt(node.Left, key);
            if (child != node.Left)
            {
                node.SetLeft(child);
            }
        }
        else
        {
            TracedNode child = InsertAt(node.Right, key);
            if (child != node.Right)
            {
                node.SetRight(child);
            }
        }
        _nodes.Pointer("cur", node);
        node = Skew(node);
        node = Split(node);
        return node;
    }

    /// <summary>A left child on its parent's level is a horizontal link pointing the wrong way: rotate right.</summary>
    private TracedNode Skew(TracedNode node)
    {
        TracedNode? left = node.Left;
        if (left is null || LevelOf(left) != LevelOf(node))
        {
            return node;
        }
        _t.Note($"Skew: {left.Peek()} is a left child on the level of {node.Peek()}: rotate right");
        node.SetLeft(left.Right);
        left.SetRight(node);
        return left;
    }

    /// <summary>Two horizontal links in a row make a 4-node: rotate left and lift the middle node a level.</summary>
    private TracedNode Split(TracedNode node)
    {
        TracedNode? right = node.Right;
        if (right is null || LevelOf(right.Right) != LevelOf(node))
        {
            return node;
        }
        _t.Note($"Split: {node.Peek()}, {right.Peek()} and {right.Right!.Peek()} are on one level: rotate left and lift {right.Peek()}");
        node.SetRight(right.Left);
        right.SetLeft(node);
        _level[right.Id]++;
        right.Note($"L{_level[right.Id]}");
        return right;
    }

    /// <summary>Is the key in the tree? The search of any binary search tree; levels play no part.</summary>
    public bool Contains(int key)
    {
        TracedNode? cur = _root;
        bool found = false;
        while (cur is not null && !found)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            if (key == here)
            {
                found = true;
            }
            else if (key < here)
            {
                cur = cur.Left;
            }
            else
            {
                cur = cur.Right;
            }
        }
        _nodes.Drop("cur");
        return found;
    }

    /// <summary>A new leaf, on level 1 like the leaf above it: a horizontal link, so it starts red.</summary>
    private TracedNode Create(int key)
    {
        TracedNode node = _nodes.Create(key);
        _level.Add(1);
        _red.Add(true);
        node.Note("L1");
        node.Colour("red");
        return node;
    }

    /// <summary>Paint red each node on the level of its parent, and black every other, where that has changed.</summary>
    private void Paint(TracedNode? node, int above)
    {
        if (node is null)
        {
            return;
        }
        bool red = _level[node.Id] == above;
        if (red != _red[node.Id])
        {
            _red[node.Id] = red;
            node.Colour(red ? "red" : "black");
        }
        Paint(node.Left, _level[node.Id]);
        Paint(node.Right, _level[node.Id]);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new AaTree(t);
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
