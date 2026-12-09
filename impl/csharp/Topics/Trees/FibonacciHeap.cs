// A Fibonacci heap: a lazy min-heap that tidies up only when the minimum is taken out.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A min-heap of distinct integers as a list of heap-ordered trees, the root list.
///
/// Insert only adds a one-node tree to the root list. Extract-min does the postponed work: it
/// consolidates the roots until no two have the same degree. Decrease-key cuts a node that has
/// become smaller than its parent and makes it a root; a parent that loses a second child is cut
/// as well, which keeps every tree bushy. A node that has lost one child is marked, and drawn black.
/// </summary>
public sealed class FibonacciHeap(Tracer t, TracedNodes nodes)
{
    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = nodes;
    private readonly TracedNode _head = nodes.Create(0, "H");
    private readonly List<TracedNode> _roots = [];
    private TracedNode? _min;
    private readonly Dictionary<int, TracedNode?> _parent = []; // by node number
    private readonly Dictionary<int, bool> _marked = [];
    private readonly Dictionary<int, TracedNode> _byKey = []; // to find the node an operation names
    private int _size;

    private void ShowSize()
    {
        _t.Set("size", _size);
        _t.Set("roots", _roots.Count);
    }

    /// <summary>Add a one-node tree to the root list, and nothing more.</summary>
    public void Insert(int key)
    {
        TracedNode x = _nodes.Create(key);
        _parent[x.Id] = null;
        _marked[x.Id] = false;
        _byKey[key] = x;
        _roots.Add(x);
        _head.SetChildren(_roots);
        if (_min is null)
        {
            SetMin(x);
        }
        else
        {
            int xKey = x.Value();
            int minKey = _min.Value();
            if (xKey < minKey)
            {
                SetMin(x);
            }
        }
        _size++;
        ShowSize();
    }

    private void SetMin(TracedNode? x)
    {
        _min = x;
        _nodes.Pointer("min", x);
    }

    /// <summary>Take out the minimum root, make its children roots, then consolidate.</summary>
    public int? ExtractMin()
    {
        TracedNode? z = _min;
        if (z is null)
        {
            _t.Note("The heap is empty: nothing to extract");
            return null;
        }
        int key = z.Peek();
        _t.Set("extracted", key);
        _byKey.Remove(key);
        List<TracedNode> children = z.Children();
        z.SetChildren([]);
        foreach (TracedNode child in children)
        {
            _parent[child.Id] = null;
            Unmark(child);
        }
        int at = _roots.IndexOf(z);
        _roots.RemoveAt(at);
        _roots.InsertRange(at, children);
        _head.SetChildren(_roots);
        _nodes.Free(z);
        _size--;
        if (_roots.Count > 0)
        {
            Consolidate();
        }
        else
        {
            SetMin(null);
        }
        ShowSize();
        return key;
    }

    /// <summary>Link roots of equal degree until every degree occurs once. A[d] is the root of degree d seen so far.</summary>
    private void Consolidate()
    {
        _t.Note("Consolidate: link roots of the same degree until no two are left");
        var table = new List<TracedNode?>();
        foreach (TracedNode w in _roots.ToList())
        {
            _nodes.Pointer("w", w);
            TracedNode x = w;
            int d = x.ChildCount;
            while (d < table.Count && table[d] is not null)
            {
                TracedNode y = table[d]!;
                int xKey = x.Value();
                int yKey = y.Value();
                if (yKey < xKey)
                {
                    (x, y) = (y, x);
                }
                Link(y, x);
                table[d] = null;
                _nodes.Drop($"A[{d}]");
                d++;
            }
            while (table.Count <= d)
            {
                table.Add(null);
            }
            table[d] = x;
            _nodes.Pointer($"A[{d}]", x);
        }
        _nodes.Drop("w");
        for (int d = 0; d < table.Count; d++)
        {
            if (table[d] is not null)
            {
                _nodes.Drop($"A[{d}]");
            }
        }
        // The new minimum is one of the few roots left.
        TracedNode best = _roots[0];
        int bestKey = best.Value();
        foreach (TracedNode root in _roots.Skip(1))
        {
            int key = root.Value();
            if (key < bestKey)
            {
                best = root;
                bestKey = key;
            }
        }
        SetMin(best);
    }

    /// <summary>Root y, with the larger key, becomes the last child of root x.</summary>
    private void Link(TracedNode y, TracedNode x)
    {
        _roots.Remove(y);
        x.SetChildren([.. x.Children(), y]);
        _head.SetChildren(_roots);
        _parent[y.Id] = x;
        Unmark(y);
    }

    /// <summary>Lower a key. If it is now smaller than its parent's, cut it off and make it a root.</summary>
    public void DecreaseKey(int key, int smaller)
    {
        TracedNode x = _byKey[key];
        _byKey.Remove(key);
        _byKey[smaller] = x;
        x.SetValue(smaller);
        TracedNode? p = _parent[x.Id];
        if (p is not null)
        {
            int parentKey = p.Value();
            if (smaller < parentKey)
            {
                _t.Note($"{smaller} is now smaller than its parent {parentKey}: cut it off");
                Cut(x, p);
                CascadingCut(p);
            }
            else
            {
                _t.Note($"{smaller} is not smaller than its parent {parentKey}: the order holds, nothing moves");
            }
        }
        int minKey = _min!.Value();
        if (smaller < minKey)
        {
            SetMin(x);
        }
        ShowSize();
    }

    /// <summary>Move x, with its subtree, from under p to the root list.</summary>
    private void Cut(TracedNode x, TracedNode p)
    {
        p.SetChildren(p.Children().Where(child => child != x));
        _roots.Add(x);
        _head.SetChildren(_roots);
        _parent[x.Id] = null;
        Unmark(x);
    }

    /// <summary>y has just lost a child. The first time, mark it; the second time, cut it too and go up.</summary>
    private void CascadingCut(TracedNode y)
    {
        TracedNode? z = _parent[y.Id];
        if (z is null)
        {
            return; // a root may lose any number of children
        }
        if (!_marked[y.Id])
        {
            _marked[y.Id] = true;
            y.Colour("black");
            _t.Note($"{y.Peek()} has lost a child: mark it");
        }
        else
        {
            _t.Note($"{y.Peek()} was marked and has lost a second child: cut it too");
            Cut(y, z);
            CascadingCut(z);
        }
    }

    private void Unmark(TracedNode x)
    {
        if (_marked[x.Id])
        {
            _marked[x.Id] = false;
            x.Colour("");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedNodes nodes = t.Nodes("heap", "tree");
        var heap = new FibonacciHeap(t, nodes);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string? name = operation[0].GetString();
            if (name == "insert")
            {
                heap.Insert(operation[1].GetInt32());
            }
            else if (name == "extract_min")
            {
                heap.ExtractMin();
            }
            else if (name == "decrease")
            {
                heap.DecreaseKey(operation[1].GetInt32(), operation[2].GetInt32());
            }
        }
    }
}
