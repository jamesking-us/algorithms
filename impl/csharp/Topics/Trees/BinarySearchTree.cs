// A binary search tree: smaller keys to the left of every node, larger keys to the right.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

public sealed class BinarySearchTree(Tracer t)
{
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private TracedNode? _root;

    /// <summary>Add a key. Returns false if it was already there.</summary>
    public bool Insert(int key)
    {
        if (_root is null)
        {
            _root = _nodes.Create(key);
            _nodes.Pointer("root", _root);
            return true;
        }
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
            if (key < here)
            {
                if (cur.Left is null)
                {
                    cur.SetLeft(_nodes.Create(key));
                    break;
                }
                cur = cur.Left;
            }
            else
            {
                if (cur.Right is null)
                {
                    cur.SetRight(_nodes.Create(key));
                    break;
                }
                cur = cur.Right;
            }
        }
        _nodes.Drop("cur");
        return true;
    }

    /// <summary>Is the key in the tree? Each comparison discards one whole subtree.</summary>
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

    /// <summary>Remove a key. Returns false if it was not there.</summary>
    public bool Remove(int key)
    {
        TracedNode? parent = null;
        TracedNode? cur = _root;
        while (cur is not null)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            if (key == here)
            {
                break;
            }
            parent = cur;
            cur = key < here ? cur.Left : cur.Right;
        }
        if (cur is null)
        {
            _nodes.Drop("cur");
            return false;
        }

        if (cur.Left is not null && cur.Right is not null)
        {
            // Two children: copy up the next larger key, then remove the node it came from.
            parent = cur;
            TracedNode successor = cur.Right;
            _nodes.Pointer("successor", successor);
            while (successor.Left is not null)
            {
                parent = successor;
                successor = successor.Left;
                _nodes.Pointer("successor", successor);
            }
            int moved = successor.Value();
            cur.SetValue(moved);
            cur = successor;
            _nodes.Drop("successor");
            _nodes.Pointer("cur", cur);
        }

        // Now cur has at most one child, which takes its place.
        TracedNode? child = cur.Left ?? cur.Right;
        if (parent is null)
        {
            _root = child;
            _nodes.Pointer("root", _root);
        }
        else if (parent.Left == cur)
        {
            parent.SetLeft(child);
        }
        else
        {
            parent.SetRight(child);
        }
        _nodes.Drop("cur");
        _nodes.Free(cur);
        return true;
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
        var tree = new BinarySearchTree(t);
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
        }
    }
}
