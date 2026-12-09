// An AVL tree: a binary search tree that rotates after every insert to stay balanced.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

public sealed class AvlTree(Tracer t)
{
    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private readonly List<int> _heights = [];  // levels in the subtree under each node, by node id
    private TracedNode? _root;

    public TracedNode? Root => _root;

    /// <summary>Add a key and restore the balance. Returns false if it was already there.</summary>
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
        TracedNode cur = _root;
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
                    cur.SetLeft(Create(key));
                    break;
                }
                cur = cur.Left;
            }
            else
            {
                if (cur.Right is null)
                {
                    cur.SetRight(Create(key));
                    break;
                }
                cur = cur.Right;
            }
        }
        _nodes.Drop("cur");

        // Walk back up the path: only these nodes have a subtree that grew.
        while (path.Count > 0)
        {
            TracedNode node = path[^1];
            path.RemoveAt(path.Count - 1);
            TracedNode top = Rebalance(node);
            if (top != node)
            {
                // A rotation put another node on top of this subtree: tell whoever points to it.
                if (path.Count == 0)
                {
                    _root = top;
                    _nodes.Pointer("root", _root);
                }
                else if (path[^1].Left == node)
                {
                    path[^1].SetLeft(top);
                }
                else
                {
                    path[^1].SetRight(top);
                }
                node.Mark("idle");
            }
        }
        return true;
    }

    /// <summary>Rotate if one side of the node is two levels taller. Returns the top of the subtree.</summary>
    private TracedNode Rebalance(TracedNode node)
    {
        UpdateHeight(node);
        int balance = Height(node.Left) - Height(node.Right);
        if (balance > 1)
        {
            node.Mark("active");
            TracedNode child = node.Left!;
            if (Height(child.Left) >= Height(child.Right))
            {
                _t.Note($"Left-left case: rotate right at {node.Peek()}");
            }
            else
            {
                _t.Note($"Left-right case: rotate left at {child.Peek()}, then right at {node.Peek()}");
                child = RotateLeft(child);
                node.SetLeft(child);
            }
            return RotateRight(node);
        }
        if (balance < -1)
        {
            node.Mark("active");
            TracedNode child = node.Right!;
            if (Height(child.Right) >= Height(child.Left))
            {
                _t.Note($"Right-right case: rotate left at {node.Peek()}");
            }
            else
            {
                _t.Note($"Right-left case: rotate right at {child.Peek()}, then left at {node.Peek()}");
                child = RotateRight(child);
                node.SetRight(child);
            }
            return RotateLeft(node);
        }
        return node;
    }

    /// <summary>Lift the left child above the node. The caller links the returned node in its place.</summary>
    private TracedNode RotateRight(TracedNode node)
    {
        TracedNode pivot = node.Left!;
        node.SetLeft(pivot.Right);  // the keys between the two change sides
        pivot.SetRight(node);
        UpdateHeight(node);
        UpdateHeight(pivot);
        return pivot;
    }

    /// <summary>Lift the right child above the node. The caller links the returned node in its place.</summary>
    private TracedNode RotateLeft(TracedNode node)
    {
        TracedNode pivot = node.Right!;
        node.SetRight(pivot.Left);  // the keys between the two change sides
        pivot.SetLeft(node);
        UpdateHeight(node);
        UpdateHeight(pivot);
        return pivot;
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

    /// <summary>A new leaf. Its subtree is one level tall.</summary>
    private TracedNode Create(int key)
    {
        _heights.Add(1);
        TracedNode node = _nodes.Create(key);
        node.Note("h=1");
        return node;
    }

    /// <summary>The number of levels in the subtree under the node; 0 for an empty subtree.</summary>
    public int Height(TracedNode? node) => node is null ? 0 : _heights[node.Id];

    private void UpdateHeight(TracedNode node)
    {
        int height = 1 + Math.Max(Height(node.Left), Height(node.Right));
        if (height != _heights[node.Id])
        {
            _heights[node.Id] = height;
            node.Note($"h={height}");
        }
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
        var tree = new AvlTree(t);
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
            }
        }
    }
}
