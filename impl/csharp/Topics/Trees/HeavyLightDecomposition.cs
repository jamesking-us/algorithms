// Heavy-light decomposition: cut a tree into chains so that any path crosses only O(log n) of them, and lay each chain out as one stretch of an array.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Path sums on a rooted tree whose nodes carry values.
/// Every node's heavy child is the child with the largest subtree; the edge to it is heavy and
/// the edges to its other children are light. Heavy edges join into chains. The chains are laid
/// out one after another in `base`, each from its top node down, so every chain, and every
/// stretch of one, is a contiguous range. Going down a light edge at least halves the subtree,
/// so a path from any node to the root crosses at most log2(n) light edges.
/// </summary>
public sealed class HeavyLightDecomposition
{
    private const int None = -1;

    private readonly Tracer _t;
    private readonly TracedGraph _tree;
    private readonly TracedArray _values;
    private readonly int _n;
    private readonly int[] _parent;
    private readonly int[] _depth;
    private readonly int[] _size;
    private readonly int[] _heavy;
    private readonly List<int>[] _children;
    private readonly int[] _head; // the top node of each node's chain
    private readonly int[] _pos; // each node's position in base
    private readonly int[] _nodeAt; // the node at each position of base
    private readonly TracedArray _base;
    private readonly TracedArray _prefix;
    private int _nextPos;
    private readonly List<int> _marked = []; // nodes the last query marked

    public HeavyLightDecomposition(Tracer t, TracedGraph tree, int root, TracedArray values)
    {
        _t = t;
        _tree = tree;
        _values = values;
        _n = tree.Size;
        _parent = Enumerable.Repeat(None, _n).ToArray();
        _depth = new int[_n];
        _size = new int[_n];
        _heavy = Enumerable.Repeat(None, _n).ToArray();
        _children = Enumerable.Range(0, _n).Select(_ => new List<int>()).ToArray();
        _head = new int[_n];
        _pos = new int[_n];
        _nodeAt = new int[_n];
        _base = t.Array("base", new int[_n]);
        _prefix = t.Array("prefix", new int[_n + 1]);
        t.Legend("tree", "Heavy edge");
        t.Legend("pivot", "Chain head");
        _t.Note("Depth-first: the size of every subtree (beside each node), and each node's heavy child");
        Sizes(root);
        _t.Note("Lay out the chains: follow heavy edges first, so a chain fills consecutive positions (now beside each node)");
        _tree.MarkNode(root, "pivot");
        Decompose(root, root);
        PrefixSums();
    }

    /// <summary>The size of u's subtree, and its heavy child: the child with the largest subtree (the first, on a tie).</summary>
    private void Sizes(int u)
    {
        _size[u] = 1;
        foreach (int v in _tree.Neighbors(u))
        {
            if (v == _parent[u])
            {
                continue;
            }
            _parent[v] = u;
            _depth[v] = _depth[u] + 1;
            _children[u].Add(v);
            Sizes(v);
            _size[u] += _size[v];
            if (_heavy[u] == None || _size[v] > _size[_heavy[u]])
            {
                _heavy[u] = v;
            }
        }
        _tree.SetValue(u, _size[u]);
    }

    /// <summary>Give u the next position, continue its chain down the heavy edge, then start a new chain at each light child.</summary>
    private void Decompose(int u, int head)
    {
        _head[u] = head;
        _pos[u] = _nextPos;
        _nodeAt[_nextPos] = u;
        _nextPos++;
        _tree.SetValue(u, _pos[u]);
        int value = _values.Get(u);
        _base.Set(_pos[u], value);
        if (_heavy[u] != None)
        {
            _tree.MarkEdge(u, _heavy[u], "tree");
            Decompose(_heavy[u], head);
        }
        foreach (int v in _children[u])
        {
            if (v != _heavy[u])
            {
                _tree.MarkNode(v, "pivot"); // a light child starts a chain of its own
                Decompose(v, v);
            }
        }
    }

    /// <summary>prefix[i] is the sum of base[0..i-1], so any stretch of base sums with two reads.</summary>
    private void PrefixSums()
    {
        _t.Note("Prefix sums over base: the sum of base[l..r] is prefix[r + 1] - prefix[l]");
        int running = 0;
        for (int i = 0; i < _n; i++)
        {
            running += _base.Get(i);
            _prefix.Set(i + 1, running);
        }
    }

    /// <summary>The sum of the values on the path from u to v: one chain segment at a time.</summary>
    public int PathSum(int u, int v)
    {
        foreach (int node in _marked)
        {
            _tree.MarkNode(node, _head[node] == node ? "pivot" : "idle");
        }
        _marked.Clear();
        _t.Note($"Path from {_tree.Label(u)} to {_tree.Label(v)}");
        Mark(u, "target");
        Mark(v, "target");
        int total = 0;
        int segments = 0;
        while (_head[u] != _head[v])
        {
            // The node whose chain head is deeper climbs: its whole stretch up to that head is on the path.
            if (_depth[_head[u]] < _depth[_head[v]])
            {
                (u, v) = (v, u);
            }
            int top = _head[u];
            total += Segment(_pos[top], _pos[u]);
            segments++;
            _t.Set("segments", segments);
            u = _parent[top]; // cross the light edge above the chain
        }
        if (_depth[u] > _depth[v])
        {
            (u, v) = (v, u);
        }
        _t.Note("Both ends are on one chain now: one last stretch");
        total += Segment(_pos[u], _pos[v]);
        segments++;
        _t.Set("segments", segments);
        _t.Set("sum", total);
        _base.Range("segment", 0, -1);
        return total;
    }

    /// <summary>The sum of base[lo..hi], a stretch of one chain, from two prefix sums.</summary>
    private int Segment(int lo, int hi)
    {
        _base.Range("segment", lo, hi);
        for (int i = lo; i <= hi; i++)
        {
            Mark(_nodeAt[i], "path");
        }
        int upper = _prefix.Get(hi + 1);
        int lower = _prefix.Get(lo);
        return upper - lower;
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
        TracedArray values = t.Array("values", input.GetProperty("values"));
        var decomposition = new HeavyLightDecomposition(t, tree, input.GetProperty("root").GetInt32(), values);
        foreach (JsonElement query in input.GetProperty("queries").EnumerateArray())
        {
            decomposition.PathSum(query[0].GetInt32(), query[1].GetInt32());
        }
    }
}
