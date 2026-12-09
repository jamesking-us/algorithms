// A treap: a binary search tree by key that is at the same time a heap by random priority.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Keys in a binary search tree in which every node also has a random priority.
/// Two orders hold at once. By key it is a search tree: smaller keys to the left, larger
/// to the right. By priority it is a heap: no node has a higher priority than its parent.
/// The keys and priorities together fix the shape, whatever order the keys arrive in.
/// </summary>
public sealed class Treap(Tracer t, Prng prng)
{
    private const int PriorityBound = 100;  // priorities are drawn below this: small enough to read beside a node

    private readonly Tracer _t = t;
    private readonly Prng _prng = prng;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private readonly List<int> _priorities = [];  // the priority of each node, by node id
    private TracedNode? _root;

    public TracedNode? Root => _root;

    /// <summary>Add a key as a leaf, then rotate it up while it outranks its parent. False if it was there.</summary>
    public bool Insert(int key)
    {
        if (_root is null)
        {
            _root = Create(key);
            _nodes.Pointer("root", _root);
            return true;
        }
        // Walk down as in any binary search tree, remembering the path.
        var path = new List<TracedNode>();
        TracedNode? cur = _root;
        while (cur is not null)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            if (key == here)
            {
                _nodes.Drop("cur");
                return false;
            }
            path.Add(cur);
            cur = key < here ? cur.Left : cur.Right;
        }
        TracedNode node = Create(key);
        if (key < path[^1].Peek())
        {
            path[^1].SetLeft(node);
        }
        else
        {
            path[^1].SetRight(node);
        }
        _nodes.Pointer("cur", node);

        // The search-tree order holds. Restore the heap order: a rotation keeps the first and mends the second.
        while (path.Count > 0 && Priority(node) > Priority(path[^1]))
        {
            TracedNode parent = path[^1];
            path.RemoveAt(path.Count - 1);
            string side = parent.Left == node ? "right" : "left";
            _t.Note($"{node.Peek()} has priority {Priority(node)}, higher than {Priority(parent)} "
                + $"of its parent {parent.Peek()}: rotate {side} at {parent.Peek()}");
            RotateUp(node, parent, path.Count > 0 ? path[^1] : null);
        }
        _nodes.Drop("cur");
        return true;
    }

    /// <summary>Rotate the key's node down until it is a leaf, then cut it off. False if it was not there.</summary>
    public bool Remove(int key)
    {
        if (_root is null)
        {
            return false;
        }
        TracedNode? parent = null;
        TracedNode? node = _root;
        while (node is not null)
        {
            _nodes.Pointer("cur", node);
            int here = node.Value();
            if (key == here)
            {
                break;
            }
            parent = node;
            node = key < here ? node.Left : node.Right;
        }
        if (node is null)
        {
            _nodes.Drop("cur");
            return false;
        }

        // Each rotation lifts the child with the higher priority, so the heap order holds everywhere else.
        while (node.Left is not null || node.Right is not null)
        {
            TracedNode child;
            if (node.Right is null)
            {
                child = node.Left!;
                _t.Note($"Remove {key}: lift {child.Peek()}, its only child");
            }
            else if (node.Left is null)
            {
                child = node.Right;
                _t.Note($"Remove {key}: lift {child.Peek()}, its only child");
            }
            else
            {
                child = Priority(node.Left) >= Priority(node.Right) ? node.Left : node.Right;
                _t.Note($"Remove {key}: lift {child.Peek()}, the child with the higher priority "
                    + $"({Priority(node.Left)} on the left, {Priority(node.Right)} on the right)");
            }
            RotateUp(child, node, parent);
            parent = child;
        }
        if (parent is null)
        {
            _root = null;
            _nodes.Pointer("root", _root);
        }
        else if (parent.Left == node)
        {
            parent.SetLeft(null);
        }
        else
        {
            parent.SetRight(null);
        }
        _nodes.Drop("cur");
        _nodes.Free(node);
        return true;
    }

    /// <summary>Is the key in the tree? The same search as in any binary search tree.</summary>
    public bool Contains(int key)
    {
        if (_root is null)
        {
            return false;
        }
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

    /// <summary>A new node with the next random priority, shown beside it.</summary>
    private TracedNode Create(int key)
    {
        int priority = _prng.NextInt(PriorityBound);
        _priorities.Add(priority);
        TracedNode node = _nodes.Create(key);
        node.Note($"p={priority}");
        return node;
    }

    public int Priority(TracedNode node) => _priorities[node.Id];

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
        var tree = new Treap(t, new Prng(input.GetProperty("seed").GetUInt64()));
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
