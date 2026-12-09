// Disjoint sets (union-find): a forest in which each tree is one set, named by its root.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

public sealed class UnionFind
{
    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly bool _bySize;
    private readonly bool _compress;
    private readonly TracedNode[] _elements;
    private readonly int[] _sizes;  // elements in the tree under each root; stale for other nodes

    /// <summary>Elements 0..count-1, each alone in its own set. The flags switch the optimisations.</summary>
    public UnionFind(Tracer t, int count, bool bySize = true, bool compress = true)
    {
        _t = t;
        _nodes = t.Nodes("sets", "tree");
        _bySize = bySize;
        _compress = compress;
        _elements = new TracedNode[count];
        _sizes = new int[count];
        for (int x = 0; x < count; x++)
        {
            _elements[x] = _nodes.Create(x);
            _sizes[x] = 1;
        }
    }

    /// <summary>The root of the tree that holds x. Two elements are in one set if their roots match.</summary>
    public int Find(int x)
    {
        TracedNode cur = _elements[x];
        _nodes.Pointer("cur", cur);
        while (cur.Parent is not null)
        {
            cur = cur.Parent;
            _nodes.Pointer("cur", cur);
        }
        TracedNode root = cur;
        if (_compress)
        {
            // Path compression: point every node that was passed straight at the root.
            TracedNode node = _elements[x];
            while (node != root && node.Parent != root)
            {
                TracedNode above = node.Parent!;
                node.SetParent(root);
                node = above;
            }
        }
        _nodes.Drop("cur");
        return root.Peek();
    }

    /// <summary>Merge the sets that hold a and b. Returns false if they were already one set.</summary>
    public bool Union(int a, int b)
    {
        int rootA = Find(a);
        int rootB = Find(b);
        if (rootA == rootB)
        {
            _t.Note($"{a} and {b} have the same root: they are already in one set");
            return false;
        }
        int small = rootA;  // without union by size, a's tree always goes under b's
        int large = rootB;
        if (_bySize)
        {
            if (_sizes[rootA] > _sizes[rootB])
            {
                small = rootB;
                large = rootA;
            }
            _t.Note($"Union by size: root {small} (size {_sizes[small]}) goes under root {large} (size {_sizes[large]})");
        }
        _elements[small].SetParent(_elements[large]);
        _sizes[large] += _sizes[small];
        return true;
    }

    /// <summary>Each element's parent, or null for a root, untraced.</summary>
    public int?[] Parents() => _elements.Select(node => node.Parent?.Peek()).ToArray();

    /// <summary>The number of elements in the tree under a root, untraced.</summary>
    public int SizeOf(int root) => _sizes[root];

    public static void Run(JsonElement input, Tracer t)
    {
        var sets = new UnionFind(
            t,
            input.GetProperty("size").GetInt32(),
            input.GetProperty("union_by_size").GetBoolean(),
            input.GetProperty("path_compression").GetBoolean());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            int a = operation[1].GetInt32();
            if (name == "union")
            {
                int b = operation[2].GetInt32();
                t.Note($"Union {a} and {b}");
                sets.Union(a, b);
            }
            else if (name == "find")
            {
                t.Note($"Find {a}");
                sets.Find(a);
            }
        }
    }
}
