// Centroid decomposition: remove a node that splits the tree into pieces of at most half its size, and repeat in every piece.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Builds the centroid tree of a tree.
/// A centroid of a tree of `total` nodes is a node whose removal leaves no piece of more than
/// total / 2 nodes; every tree has one. Removing it and recursing into each piece gives the
/// centroid tree: its root is the first centroid and the children of a centroid are the
/// centroids of the pieces it left. Every piece is at most half the size of the one before,
/// so the centroid tree is at most log2(n) + 1 levels deep.
/// </summary>
public sealed class CentroidDecomposition
{
    private const int None = -1;

    private readonly Tracer _t;
    private readonly TracedGraph _tree;
    private readonly bool[] _removed;
    private readonly int[] _size;
    private readonly TracedNodes _centroids;

    /// <summary>The centroids in the order they are found.</summary>
    public List<int> Order { get; } = [];

    public CentroidDecomposition(Tracer t, TracedGraph tree)
    {
        _t = t;
        _tree = tree;
        _removed = new bool[tree.Size];
        _size = new int[tree.Size];
        _centroids = t.Nodes("centroid tree", "tree");
        t.Legend("done", "Removed centroid");
        t.Legend("rejected", "Cut");
    }

    /// <summary>The centroid tree of the piece that contains <paramref name="entry"/>.</summary>
    public TracedNode Decompose(int entry) => Decompose(entry, null, "");

    private TracedNode Decompose(int entry, TracedNode? above, string field)
    {
        int total = Sizes(entry, None);
        if (total > 1)
        {
            _t.Note($"A piece of {total} nodes: from {_tree.Label(entry)}, step towards any part of more than {total / 2}");
        }
        int centroid = Find(entry, total);
        _removed[centroid] = true;
        Order.Add(centroid);
        _tree.MarkNode(centroid, "done");
        TracedNode node = _centroids.Create(centroid, _tree.Label(centroid));
        above?.SetChild(field, node);
        var pieces = new List<int>();
        foreach (int v in _tree.Neighbors(centroid))
        {
            if (!_removed[v])
            {
                pieces.Add(v);
            }
        }
        foreach (int v in pieces)
        {
            _tree.MarkEdge(centroid, v, "rejected"); // removing the centroid cuts its edges
        }
        if (pieces.Count > 0)
        {
            _t.Note($"Remove {_tree.Label(centroid)}: {pieces.Count} piece{(pieces.Count > 1 ? "s" : "")} left, " +
                    $"none bigger than {total / 2}");
        }
        for (int k = 0; k < pieces.Count; k++)
        {
            Decompose(pieces[k], node, k.ToString());
        }
        return node;
    }

    /// <summary>The size of u's subtree within its piece, with the piece hung from the node the search began at.</summary>
    private int Sizes(int u, int parent)
    {
        _size[u] = 1;
        foreach (int v in _tree.Neighbors(u))
        {
            if (v != parent && !_removed[v])
            {
                _size[u] += Sizes(v, u);
            }
        }
        _tree.SetValue(u, _size[u]);
        return _size[u];
    }

    /// <summary>Walk from the entry towards a part of more than total / 2 nodes until there is none.</summary>
    private int Find(int entry, int total)
    {
        int u = entry;
        int cameFrom = None;
        var walked = new List<int> { u };
        _tree.MarkNode(u, "active");
        while (true)
        {
            int heavier = None;
            foreach (int v in _tree.Neighbors(u))
            {
                if (heavier == None && v != cameFrom && !_removed[v] && 2 * _size[v] > total)
                {
                    heavier = v;
                }
            }
            if (heavier == None)
            {
                break; // every part below u is at most half, and so is the part above: total - size[u] < total / 2
            }
            cameFrom = u;
            u = heavier;
            walked.Add(u);
            _tree.MarkNode(u, "active");
        }
        for (int k = 0; k + 1 < walked.Count; k++)
        {
            _tree.MarkNode(walked[k], "idle");
        }
        return u;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph tree = t.Graph("tree", input.GetProperty("tree"));
        var decomposition = new CentroidDecomposition(t, tree);
        decomposition.Decompose(input.GetProperty("start").GetInt32());
    }
}
