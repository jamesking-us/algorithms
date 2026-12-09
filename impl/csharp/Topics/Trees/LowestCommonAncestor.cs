// Lowest common ancestor by binary lifting: a table of every node's 1st, 2nd, 4th, 8th... ancestor lets two nodes climb to where their paths meet in O(log n) jumps.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Answers lowest-common-ancestor queries on a rooted tree.
/// up[k][v] is the ancestor 2^k levels above v. The root counts as its own parent, so a
/// jump past the top stops at the root. Each row follows from the row above:
/// up[k][v] = up[k - 1][up[k - 1][v]], two jumps of half the length.
/// </summary>
public sealed class LowestCommonAncestor
{
    private readonly Tracer _t;
    private readonly TracedGraph _tree;
    private readonly int _n;
    private readonly int _levels;
    private readonly TracedGrid _up;
    private readonly int[] _depth;
    private readonly List<int> _marked = []; // nodes the last query marked

    public LowestCommonAncestor(Tracer t, TracedGraph tree, int root)
    {
        _t = t;
        _tree = tree;
        _n = tree.Size;
        _levels = 1;
        while ((1 << _levels) < _n)
        {
            _levels++; // jumps of 1, 2, ..., 2^(levels - 1) add up to at least n - 1, the deepest depth
        }
        var rows = Enumerable.Range(0, _levels).Select(k => $"{1 << k} up").ToList();
        _up = t.Table("up", rows, Enumerable.Range(0, _n).Select(tree.Label).ToList());
        _depth = new int[_n];
        Parents(root);
        Fill();
    }

    /// <summary>Breadth-first from the root: every node's depth (beside it) and parent (row 1 up).</summary>
    private void Parents(int root)
    {
        _t.Note("Breadth-first from the root: the depth of each node, and its parent in row 1 up");
        TracedQueue queue = _t.Queue("queue", of: "tree");
        var seen = new bool[_n];
        seen[root] = true;
        _tree.SetValue(root, 0);
        _up.Set(0, root, root); // the root is its own parent
        queue.Push(root);
        while (!queue.IsEmpty)
        {
            int u = queue.Pop();
            foreach (int v in _tree.Neighbors(u))
            {
                if (!seen[v])
                {
                    seen[v] = true;
                    _depth[v] = _depth[u] + 1;
                    _tree.SetValue(v, _depth[v]);
                    _up.Set(0, v, u);
                    queue.Push(v);
                }
            }
        }
    }

    /// <summary>Row k from row k - 1: going up 2^k is going up 2^(k-1) twice.</summary>
    private void Fill()
    {
        for (int k = 1; k < _levels; k++)
        {
            _t.Note($"Row {1 << k} up: {1 << (k - 1)} up, then {1 << (k - 1)} up again from there");
            for (int v = 0; v < _n; v++)
            {
                int halfway = _up.Get(k - 1, v);
                int above = _up.Get(k - 1, halfway);
                _up.Set(k, v, above);
            }
        }
    }

    /// <summary>The deepest node that is an ancestor of both a and b (a node counts as its own ancestor).</summary>
    public int Lca(int a, int b)
    {
        foreach (int node in _marked)
        {
            _tree.MarkNode(node, "idle");
        }
        _marked.Clear();
        _t.Note($"Lowest common ancestor of {_tree.Label(a)} and {_tree.Label(b)}");
        Mark(a, "active");
        Mark(b, "active");
        if (_depth[a] < _depth[b])
        {
            (a, b) = (b, a); // let a be the deeper one
        }
        int diff = _depth[a] - _depth[b];
        if (diff > 0)
        {
            _t.Note($"{_tree.Label(a)} is {diff} levels deeper: lift it by the powers of two that add up to {diff}");
        }
        for (int k = 0; k < _levels; k++)
        {
            if (((diff >> k) & 1) == 1)
            {
                int above = _up.Get(k, a);
                Climb(a, above);
                a = above;
            }
        }
        if (a == b)
        {
            _t.Note("They meet: one node was an ancestor of the other");
        }
        else
        {
            _t.Note("Same depth, different nodes: lift both by each power of two, largest first, unless they would meet");
            for (int k = _levels - 1; k >= 0; k--)
            {
                int aboveA = _up.Get(k, a);
                int aboveB = _up.Get(k, b);
                if (aboveA != aboveB) // still below the meeting point: take the jump
                {
                    Climb(a, aboveA);
                    Climb(b, aboveB);
                    a = aboveA;
                    b = aboveB;
                }
            }
            int parent = _up.Get(0, a); // a and b are now children of the answer
            Mark(a, "visited");
            Mark(b, "visited");
            a = parent;
        }
        Mark(a, "path");
        _t.Set("lca", _tree.Label(a));
        return a;
    }

    /// <summary>Show a climber leaving one node for another.</summary>
    private void Climb(int oldNode, int newNode)
    {
        Mark(oldNode, "visited");
        Mark(newNode, "active");
    }

    private void Mark(int node, string state)
    {
        _tree.MarkNode(node, state);
        if (!_marked.Contains(node))
        {
            _marked.Add(node);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph tree = t.Graph("tree", input.GetProperty("tree"));
        var lifting = new LowestCommonAncestor(t, tree, input.GetProperty("root").GetInt32());
        foreach (JsonElement query in input.GetProperty("queries").EnumerateArray())
        {
            lifting.Lca(query[0].GetInt32(), query[1].GetInt32());
        }
    }
}
