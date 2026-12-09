// An order statistic tree: a binary search tree in which every node knows the size of its subtree, so the k-th smallest key and the rank of a key are each one walk down.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Distinct integer keys in a binary search tree (not rebalanced), each node augmented with its subtree size.
/// size(node) = size(node.left) + 1 + size(node.right), shown beside each node as s=.
/// The keys smaller than a node's key within its subtree are exactly those in its left
/// subtree, so size(node.left) says where the node's key stands among them.
/// </summary>
public sealed class OrderStatisticTree
{
    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly List<int> _sizes = []; // the subtree size of each node, by node id
    private readonly List<TracedNode> _marked = []; // nodes the last operation marked
    private TracedNode? _root;

    public OrderStatisticTree(Tracer t)
    {
        _t = t;
        _nodes = t.Nodes("tree", "tree");
        t.Legend("visited", "Counted as smaller");
        t.Legend("rejected", "Larger");
    }

    private int Size(TracedNode? node) => node is null ? 0 : _sizes[node.Id];

    private void SetSize(TracedNode node, int size)
    {
        _sizes[node.Id] = size;
        node.Note($"s={size}");
    }

    /// <summary>Add a key as a new leaf, then add one to the size of every node above it. False if it was there.</summary>
    public bool Insert(int key)
    {
        ClearMarks();
        if (_root is null)
        {
            _root = Create(key);
            _nodes.Pointer("root", _root);
            return true;
        }
        var path = new List<TracedNode>();
        TracedNode? cur = _root;
        while (cur is not null)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            if (key == here)
            {
                _t.Note($"{key} is already stored: nothing changes");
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
        // Each node on the path now has one more key below it.
        for (int i = path.Count - 1; i >= 0; i--)
        {
            _nodes.Pointer("cur", path[i]);
            SetSize(path[i], Size(path[i]) + 1);
        }
        _nodes.Drop("cur");
        return true;
    }

    /// <summary>The k-th smallest key, counting from 1, or null if there are fewer than k keys.</summary>
    public int? Select(int k)
    {
        ClearMarks();
        if (k < 1 || k > Size(_root))
        {
            _t.Note($"There are {Size(_root)} keys: no key is number {k}");
            return null;
        }
        _t.Set("k", k);
        TracedNode cur = _root!;
        while (true)
        {
            _nodes.Pointer("cur", cur);
            int smaller = Size(cur.Left); // keys below cur that are smaller than cur's key
            if (k <= smaller)
            {
                Mark(cur, "rejected"); // this key and all to its right are too large
                cur = cur.Left!;
            }
            else if (k == smaller + 1)
            {
                break;
            }
            else
            {
                if (cur.Left is not null)
                {
                    Mark(cur.Left, "visited");
                }
                Mark(cur, "visited");
                k -= smaller + 1; // skip this node and its left subtree
                _t.Set("k", k);
                cur = cur.Right!;
            }
        }
        int key = cur.Value();
        Mark(cur, "path");
        _nodes.Drop("cur");
        return key;
    }

    /// <summary>The key's position in sorted order, counting from 1: one more than the number of smaller keys stored.</summary>
    public int Rank(int key)
    {
        ClearMarks();
        int smaller = 0;
        _t.Set("smaller", smaller);
        bool found = false;
        TracedNode? cur = _root;
        while (cur is not null && !found)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            if (key < here)
            {
                Mark(cur, "rejected");
                cur = cur.Left;
            }
            else
            {
                if (cur.Left is not null)
                {
                    Mark(cur.Left, "visited");
                }
                smaller += Size(cur.Left); // the whole left subtree is smaller
                if (key == here)
                {
                    Mark(cur, "path");
                    found = true;
                }
                else
                {
                    Mark(cur, "visited");
                    smaller += 1;
                    cur = cur.Right;
                }
                _t.Set("smaller", smaller);
            }
        }
        if (_root is not null)
        {
            _nodes.Drop("cur");
        }
        if (found)
        {
            _t.Note($"{key} is number {smaller + 1} in sorted order");
        }
        else
        {
            _t.Note($"{key} is not stored. {smaller} keys are smaller, so it would be number {smaller + 1}");
        }
        return smaller + 1;
    }

    private TracedNode Create(int key)
    {
        TracedNode node = _nodes.Create(key);
        _sizes.Add(1);
        node.Note("s=1");
        return node;
    }

    private void Mark(TracedNode node, string state)
    {
        node.Mark(state);
        _marked.Add(node);
    }

    private void ClearMarks()
    {
        foreach (TracedNode node in _marked)
        {
            node.Mark("idle");
        }
        _marked.Clear();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new OrderStatisticTree(t);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            int argument = operation[1].GetInt32();
            switch (name)
            {
                case "insert":
                    tree.Insert(argument);
                    break;
                case "select":
                    tree.Select(argument);
                    break;
                case "rank":
                    tree.Rank(argument);
                    break;
            }
        }
    }
}
