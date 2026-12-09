// A scapegoat tree: a binary search tree that rebuilds a whole subtree, perfectly balanced, when a key lands too deep.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Keys in a binary search tree that stores nothing in its nodes but the keys.
///
/// With alpha = 2/3, a node is unbalanced when one of its children holds more than 2/3 of
/// the keys under it. Inserting walks down as in any search tree. If the new key ends deeper
/// than log base 3/2 of the number of keys, some node on the way down must be unbalanced:
/// walking back up and counting subtree sizes finds one, the scapegoat, and its whole
/// subtree is rebuilt perfectly balanced. Laid out in order, the keys of the subtree fill
/// the array below the tree; the middle one becomes the top and each half is rebuilt the
/// same way.
/// </summary>
public sealed class ScapegoatTree
{
    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly TracedArray _order;
    private readonly int _capacity;
    private TracedNode? _root;
    private int _size;

    public ScapegoatTree(Tracer t, int capacity)
    {
        _t = t;
        _nodes = t.Nodes("tree", "tree");
        _order = t.Array("keys", new int[capacity]);
        _capacity = capacity;
        _order.Extent(0, capacity);
    }

    /// <summary>The largest h with 1.5^h &lt;= size: no key may be deeper than this. Worked in whole numbers, as 3^h &lt;= size * 2^h.</summary>
    public static int DepthLimit(int size)
    {
        int h = 0;
        long threes = 1;
        long twos = 1;
        while (threes * 3 <= size * twos * 2)
        {
            threes *= 3;
            twos *= 2;
            h++;
        }
        return h;
    }

    /// <summary>Is the key in the tree? The search of any binary search tree.</summary>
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

    /// <summary>Add a key as a new leaf; if it is too deep, rebuild the subtree of a scapegoat above it. False if it was there.</summary>
    public bool Insert(int key)
    {
        if (_root is null)
        {
            _root = _nodes.Create(key);
            _nodes.Pointer("root", _root);
            _size = 1;
            _t.Set("size", _size);
            return true;
        }
        var path = new List<TracedNode>();
        TracedNode? node = null;
        TracedNode cur = _root;
        while (node is null)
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
                    node = _nodes.Create(key);
                    cur.SetLeft(node);
                }
                cur = cur.Left!;
            }
            else
            {
                if (cur.Right is null)
                {
                    node = _nodes.Create(key);
                    cur.SetRight(node);
                }
                cur = cur.Right!;
            }
        }
        _nodes.Drop("cur");
        _size++;
        int depth = path.Count;
        int limit = DepthLimit(_size);
        _t.Set("size", _size);
        _t.Set("depth", depth);
        _t.Set("depth limit", limit);
        if (depth > limit)
        {
            _t.Note($"{key} is at depth {depth}, deeper than {limit}, the limit for {_size} keys: find a scapegoat");
            FindScapegoat(node, path);
        }
        return true;
    }

    /// <summary>Walk up from the new node, counting subtree sizes, to the first node with a child of more than 2/3 of its size.</summary>
    private void FindScapegoat(TracedNode node, List<TracedNode> path)
    {
        TracedNode child = node;
        int childSize = 1;
        for (int k = path.Count - 1; k >= 0; k--)
        {
            TracedNode parent = path[k];
            TracedNode? sibling = parent.Left == child ? parent.Right : parent.Left;
            int parentSize = childSize + Count(sibling) + 1;
            parent.Note($"n={parentSize}");
            if (3 * childSize > 2 * parentSize)
            {
                _t.Note($"{parent.Peek()} is the scapegoat: {childSize} of the {parentSize} keys under it are on one side, more than 2/3");
                parent.Mark("pivot");
                TracedNode? above = k > 0 ? path[k - 1] : null;
                Rebuild(parent, above, parentSize);
                for (int j = k; j < path.Count; j++)
                {
                    path[j].Note("");
                }
                return;
            }
            child = parent;
            childSize = parentSize;
        }
    }

    /// <summary>The number of keys in a subtree, untraced: a real scapegoat tree counts them by walking it.</summary>
    private static int Count(TracedNode? node) => node is null ? 0 : 1 + Count(node.Left) + Count(node.Right);

    /// <summary>Take the subtree under <c>top</c> apart into a row of keys in order, then build it again, perfectly balanced.</summary>
    private void Rebuild(TracedNode top, TracedNode? above, int size)
    {
        bool onLeft = above is not null && above.Left == top;
        if (above is not null)
        {
            if (onLeft)
            {
                above.SetLeft(null);
            }
            else
            {
                above.SetRight(null);
            }
        }
        var flat = new List<TracedNode>();
        Flatten(top, flat);
        TracedNode newTop = Build(flat, 0, size - 1)!;
        _order.Range("part", 1, 0);
        top.Mark("idle");
        if (above is null)
        {
            _root = newTop;
            _nodes.Pointer("root", _root);
        }
        else if (onLeft)
        {
            above.SetLeft(newTop);
        }
        else
        {
            above.SetRight(newTop);
        }
        _order.Extent(0, _capacity);
    }

    /// <summary>An in-order walk that writes each key into the array and unlinks its node.</summary>
    private void Flatten(TracedNode node, List<TracedNode> flat)
    {
        TracedNode? left = node.Left;
        TracedNode? right = node.Right;
        if (left is not null)
        {
            node.SetLeft(null);
            Flatten(left, flat);
        }
        _order.Set(flat.Count, node.Peek());
        flat.Add(node);
        if (right is not null)
        {
            node.SetRight(null);
            Flatten(right, flat);
        }
    }

    /// <summary>The middle key of flat[lo..hi] on top, and each half built the same way below it.</summary>
    private TracedNode? Build(List<TracedNode> flat, int lo, int hi)
    {
        if (lo > hi)
        {
            return null;
        }
        _order.Range("part", lo, hi);
        int mid = (lo + hi) / 2;
        TracedNode node = flat[mid];
        TracedNode? left = Build(flat, lo, mid - 1);
        if (left is not null)
        {
            node.SetLeft(left);
        }
        TracedNode? right = Build(flat, mid + 1, hi);
        if (right is not null)
        {
            node.SetRight(right);
        }
        return node;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Scapegoat");
        int inserts = 0;
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            if (operation[0].GetString() == "insert")
            {
                inserts++;
            }
        }
        var tree = new ScapegoatTree(t, Math.Max(1, inserts));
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
