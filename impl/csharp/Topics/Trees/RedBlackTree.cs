// A red-black tree: a binary search tree kept balanced by colouring nodes and a few rotations.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Keys in a binary search tree that obeys the red-black rules.
/// 1. Every node is red or black, and the root is black.
/// 2. A red node never has a red child.
/// 3. Every path from the root down to an empty place passes the same number of black nodes.
/// </summary>
public sealed class RedBlackTree(Tracer t)
{
    private const string Red = "red";
    private const string Black = "black";

    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private readonly List<bool> _red = [];  // the colour of each node, by node id
    private TracedNode? _root;

    public TracedNode? Root => _root;

    /// <summary>Add a key and repair the colours. Returns false if it was already there.</summary>
    public bool Insert(int key)
    {
        if (_root is null)
        {
            _root = Create(key);
            _nodes.Pointer("root", _root);
            Paint(_root, Black);
            return true;
        }
        // Walk down as in any binary search tree, remembering the path.
        var path = new List<TracedNode>();
        TracedNode cur = _root;
        TracedNode node;
        while (true)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            if (key == here)
            {
                _nodes.Drop("cur");
                return false;
            }
            path.Add(cur);
            if (key < here)
            {
                if (cur.Left is null)
                {
                    node = Create(key);
                    cur.SetLeft(node);
                    break;
                }
                cur = cur.Left;
            }
            else
            {
                if (cur.Right is null)
                {
                    node = Create(key);
                    cur.SetRight(node);
                    break;
                }
                cur = cur.Right;
            }
        }
        _nodes.Drop("cur");
        Repair(node, path);
        return true;
    }

    /// <summary><c>node</c> is red. While its parent is red too, push the problem up or rotate it away.</summary>
    private void Repair(TracedNode node, List<TracedNode> path)
    {
        while (path.Count > 0 && IsRed(path[^1]))
        {
            TracedNode parent = path[^1];
            path.RemoveAt(path.Count - 1);
            TracedNode grandparent = path[^1];  // exists and is black: a red parent is never the root
            path.RemoveAt(path.Count - 1);
            bool onLeft = grandparent.Left == parent;
            TracedNode? uncle = onLeft ? grandparent.Right : grandparent.Left;
            if (uncle is not null && IsRed(uncle))
            {
                _t.Note($"{node.Peek()} and its parent {parent.Peek()} are both red, and the uncle {uncle.Peek()} is red: recolour and move up");
                Paint(parent, Black);
                Paint(uncle, Black);
                Paint(grandparent, Red);
                node = grandparent;
                continue;
            }
            TracedNode top;
            if (onLeft)
            {
                if (parent.Right == node)
                {
                    _t.Note($"{node.Peek()} and its parent {parent.Peek()} are both red, the uncle is black, and {node.Peek()} is on the inside: rotate left at {parent.Peek()} first");
                    grandparent.SetLeft(RotateLeft(parent));
                    parent = node;
                }
                _t.Note($"Rotate right at {grandparent.Peek()} and swap the colours of {parent.Peek()} and {grandparent.Peek()}");
                top = RotateRight(grandparent);
            }
            else
            {
                if (parent.Left == node)
                {
                    _t.Note($"{node.Peek()} and its parent {parent.Peek()} are both red, the uncle is black, and {node.Peek()} is on the inside: rotate right at {parent.Peek()} first");
                    grandparent.SetRight(RotateRight(parent));
                    parent = node;
                }
                _t.Note($"Rotate left at {grandparent.Peek()} and swap the colours of {parent.Peek()} and {grandparent.Peek()}");
                top = RotateLeft(grandparent);
            }
            // A rotation put another node on top of this subtree: tell whoever points to it.
            if (path.Count == 0)
            {
                _root = top;
                _nodes.Pointer("root", _root);
            }
            else if (path[^1].Left == grandparent)
            {
                path[^1].SetLeft(top);
            }
            else
            {
                path[^1].SetRight(top);
            }
            Paint(parent, Black);
            Paint(grandparent, Red);
            return;
        }
        if (path.Count == 0 && IsRed(node))
        {
            _t.Note($"{node.Peek()} is the root: colour it black");
            Paint(node, Black);
        }
    }

    /// <summary>Lift the left child above <c>node</c>. The caller links the returned node in its place.</summary>
    private static TracedNode RotateRight(TracedNode node)
    {
        TracedNode pivot = node.Left!;
        node.SetLeft(pivot.Right);  // the keys between the two change sides
        pivot.SetRight(node);
        return pivot;
    }

    /// <summary>Lift the right child above <c>node</c>. The caller links the returned node in its place.</summary>
    private static TracedNode RotateLeft(TracedNode node)
    {
        TracedNode pivot = node.Right!;
        node.SetRight(pivot.Left);  // the keys between the two change sides
        pivot.SetLeft(node);
        return pivot;
    }

    /// <summary>Is the key in the tree? The same search as in any binary search tree; colours play no part.</summary>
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

    /// <summary>A new leaf. It is red, which leaves the count of black nodes on every path as it was.</summary>
    private TracedNode Create(int key)
    {
        _red.Add(true);
        TracedNode node = _nodes.Create(key);
        node.Colour(Red);
        return node;
    }

    /// <summary>An empty place counts as black.</summary>
    public bool IsRed(TracedNode? node) => node is not null && _red[node.Id];

    private void Paint(TracedNode node, string colour)
    {
        _red[node.Id] = colour == Red;
        node.Colour(colour);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new RedBlackTree(t);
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
