// A splay tree: a binary search tree that rotates every key it touches up to the root.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Keys in a binary search tree with no balance information at all.
/// Every operation ends by splaying: the node it reached is rotated to the root, two levels
/// at a time. Keys used recently are therefore near the top, and a long path gets about
/// half as long each time it is walked.
/// </summary>
public sealed class SplayTree(Tracer t)
{
    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private TracedNode? _root;

    public TracedNode? Root => _root;

    /// <summary>Is the key in the tree? Either way, the last node on the walk becomes the root.</summary>
    public bool Contains(int key)
    {
        if (_root is null)
        {
            return false;
        }
        List<TracedNode> path = Descend(key);
        bool found = path[^1].Peek() == key;
        if (!found)
        {
            _t.Note($"{key} is not in the tree: splay the last node on the way, {path[^1].Peek()}");
        }
        Splay(path, 0);
        return found;
    }

    /// <summary>Add a key as a leaf and splay it to the root. Returns false if it was already there.</summary>
    public bool Insert(int key)
    {
        if (_root is null)
        {
            _root = _nodes.Create(key);
            _nodes.Pointer("root", _root);
            return true;
        }
        List<TracedNode> path = Descend(key);
        TracedNode last = path[^1];
        bool added = last.Peek() != key;
        if (added)
        {
            TracedNode node = _nodes.Create(key);
            if (key < last.Peek())
            {
                last.SetLeft(node);
            }
            else
            {
                last.SetRight(node);
            }
            path.Add(node);
            _nodes.Pointer("cur", node);
        }
        Splay(path, 0);
        return added;
    }

    /// <summary>Splay the key to the root, cut the root out and join its two subtrees. False if it was not there.</summary>
    public bool Remove(int key)
    {
        if (_root is null)
        {
            return false;
        }
        List<TracedNode> path = Descend(key);
        bool found = path[^1].Peek() == key;
        if (!found)
        {
            _t.Note($"{key} is not in the tree: splay the last node on the way, {path[^1].Peek()}");
        }
        Splay(path, 0);
        if (!found)
        {
            return false;
        }
        TracedNode old = _root;
        if (old.Left is null)
        {
            _t.Note($"Remove the root {key}: nothing is smaller, so its right subtree is the whole tree");
            _root = old.Right;
        }
        else
        {
            _t.Note($"Remove the root {key}: splay the largest smaller key to the top of the left subtree, "
                + "then hang the right subtree from it");
            path = [old];
            TracedNode? cur = old.Left;
            while (cur is not null)
            {
                _nodes.Pointer("cur", cur);
                path.Add(cur);
                cur = cur.Right;
            }
            Splay(path, 1);
            TracedNode top = old.Left!;  // the largest key on the left: it has no right child
            if (old.Right is not null)
            {
                top.SetRight(old.Right);
            }
            _root = top;
        }
        _nodes.Pointer("root", _root);
        _nodes.Free(old);
        return true;
    }

    /// <summary>Walk down towards the key. The path ends at its node, or at the last node before the walk fell off.</summary>
    private List<TracedNode> Descend(int key)
    {
        var path = new List<TracedNode>();
        TracedNode? cur = _root;
        while (cur is not null)
        {
            _nodes.Pointer("cur", cur);
            path.Add(cur);
            int here = cur.Value();
            if (key == here)
            {
                break;
            }
            cur = key < here ? cur.Left : cur.Right;
        }
        _t.Set("depth", path.Count - 1);
        return path;
    }

    /// <summary>Rotate the last node of the path up until only the first <c>keep</c> nodes of the path are above it.</summary>
    private void Splay(List<TracedNode> path, int keep)
    {
        TracedNode node = Pop(path);
        while (path.Count > keep)
        {
            TracedNode parent = Pop(path);
            if (path.Count == keep)
            {
                string side = parent.Left == node ? "right" : "left";
                _t.Note($"Zig: {node.Peek()} is one level below the top: a single rotation, {side} at {parent.Peek()}");
                RotateUp(node, parent, path.Count > 0 ? path[^1] : null);
                break;
            }
            TracedNode grand = Pop(path);
            TracedNode? above = path.Count > 0 ? path[^1] : null;
            bool nodeIsLeft = parent.Left == node;
            bool parentIsLeft = grand.Left == parent;
            if (nodeIsLeft == parentIsLeft)
            {
                string side = nodeIsLeft ? "right" : "left";
                _t.Note($"Zig-zig: {node.Peek()} and its parent {parent.Peek()} are both {(nodeIsLeft ? "left" : "right")} "
                    + $"children: rotate {side} at {grand.Peek()}, then {side} at {parent.Peek()}");
                RotateUp(parent, grand, above);
                RotateUp(node, parent, above);
            }
            else
            {
                string first = nodeIsLeft ? "right" : "left";
                string second = nodeIsLeft ? "left" : "right";
                _t.Note($"Zig-zag: {node.Peek()} is a {(nodeIsLeft ? "left" : "right")} child and its parent "
                    + $"{parent.Peek()} a {(parentIsLeft ? "left" : "right")} child: "
                    + $"rotate {first} at {parent.Peek()}, then {second} at {grand.Peek()}");
                RotateUp(node, parent, grand);
                RotateUp(node, grand, above);
            }
        }
        _nodes.Drop("cur");
    }

    /// <summary>Rotate the node over its parent, then hang it where the parent was: under <c>above</c>, or as the root.</summary>
    private void RotateUp(TracedNode node, TracedNode parent, TracedNode? above)
    {
        if (parent.Left == node)
        {
            parent.SetLeft(node.Right);  // the keys between the two change sides
            node.SetRight(parent);
        }
        else
        {
            parent.SetRight(node.Left);  // the keys between the two change sides
            node.SetLeft(parent);
        }
        if (above is null)
        {
            _root = node;
            _nodes.Pointer("root", _root);
        }
        else if (above.Left == parent)
        {
            above.SetLeft(node);
        }
        else
        {
            above.SetRight(node);
        }
    }

    private static TracedNode Pop(List<TracedNode> path)
    {
        TracedNode last = path[^1];
        path.RemoveAt(path.Count - 1);
        return last;
    }

    /// <summary>The number of levels in the tree, untraced.</summary>
    public int Height()
    {
        int tallest = 0;
        var stack = new Stack<(TracedNode Node, int Level)>();
        if (_root is not null)
        {
            stack.Push((_root, 1));
        }
        while (stack.Count > 0)
        {
            (TracedNode node, int level) = stack.Pop();
            tallest = Math.Max(tallest, level);
            foreach (TracedNode? child in new[] { node.Left, node.Right })
            {
                if (child is not null)
                {
                    stack.Push((child, level + 1));
                }
            }
        }
        return tallest;
    }

    /// <summary>The keys in increasing order, untraced.</summary>
    public List<int> ToList()
    {
        var keys = new List<int>();
        var stack = new Stack<TracedNode>();
        TracedNode? node = _root;
        while (stack.Count > 0 || node is not null)
        {
            while (node is not null)
            {
                stack.Push(node);
                node = node.Left;
            }
            node = stack.Pop();
            keys.Add(node.Peek());
            node = node.Right;
        }
        return keys;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new SplayTree(t);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            int key = operation[1].GetInt32();
            switch (name)
            {
                case "insert":
                    tree.Insert(key);
                    break;
                case "contains":
                    tree.Contains(key);
                    break;
                case "remove":
                    tree.Remove(key);
                    break;
            }
            t.Set("height", tree.Height());
        }
    }
}
