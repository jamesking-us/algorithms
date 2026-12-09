// Optimal binary search tree: the search tree that makes the fewest comparisons when some keys are wanted more often.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

/// <summary>
/// The best search tree for keys in increasing order, where key k is searched for frequencies[k] times.
/// The cost of a tree is the number of comparisons all those searches make together: a key at depth d,
/// counting the root as depth 1, costs d comparisons each time it is looked up.
/// </summary>
public sealed class OptimalBinarySearchTree
{
    private readonly int[] _keys;
    private readonly int[] _frequencies;
    private readonly Tracer _t;
    private readonly TracedGrid _cost; // cost[i][j]: the best tree for keys i..j
    private readonly TracedGrid _roots; // the key at the root of that tree
    private readonly int[,] _root; // the same root, as a position among the keys
    private readonly TracedNodes _tree;

    public OptimalBinarySearchTree(int[] keys, int[] frequencies, Tracer t)
    {
        (_keys, _frequencies, _t) = (keys, frequencies, t);
        List<string> labels = keys.Select(key => key.ToString()).ToList();
        _cost = t.Table("cost", labels, labels);
        _roots = t.Table("root", labels, labels);
        _root = new int[keys.Length, keys.Length];
        _tree = t.Nodes("tree", "tree");
    }

    /// <summary>The position of the key at the root of the best tree for keys i..j.</summary>
    public int Root(int i, int j) => _root[i, j];

    /// <summary>Fill both tables, shortest ranges first, and return the cost of the best tree for all the keys.</summary>
    public int Fill()
    {
        int n = _keys.Length;
        if (n == 0)
        {
            return 0;
        }
        int[] before = new int[n + 1]; // before[k]: the frequencies of the first k keys added up
        for (int k = 0; k < n; k++)
        {
            before[k + 1] = before[k] + _frequencies[k];
            _cost.Set(k, k, _frequencies[k]); // one key: it is the root, one comparison per search
            _roots.Set(k, k, _keys[k]);
            _root[k, k] = k;
        }

        for (int length = 2; length <= n; length++)
        {
            _t.Set("range length", length);
            for (int i = 0; i + length <= n; i++)
            {
                int j = i + length - 1;
                int best = -1;
                for (int r = i; r <= j; r++) // try each key of the range as the root
                {
                    int left = r > i ? _cost.Get(i, r - 1) : 0;
                    int right = r < j ? _cost.Get(r + 1, j) : 0;
                    if (best == -1 || left + right < best) // on a tie the smaller key stays
                    {
                        best = left + right;
                        _root[i, j] = r;
                    }
                }
                // Under a root, every key of the range is one level deeper: one more comparison per search.
                _cost.Set(i, j, best + before[j + 1] - before[i]);
                _roots.Set(i, j, _keys[_root[i, j]]);
            }
        }
        _t.Set("comparisons", _cost.Value(0, n - 1));
        return _cost.Value(0, n - 1);
    }

    /// <summary>Hang the best tree for keys i..j under parent: its root first, then the two sides of the root.</summary>
    public void Grow(int i, int j, TracedNode? parent = null)
    {
        if (i > j)
        {
            return;
        }
        int r = _root[i, j];
        _roots.Mark(i, j, "path");
        TracedNode node = _tree.Create(_keys[r]);
        node.Note("×" + _frequencies[r]);
        if (parent is null)
        {
            _tree.Pointer("root", node);
        }
        else if (_keys[r] < parent.Peek())
        {
            parent.SetLeft(node);
        }
        else
        {
            parent.SetRight(node);
        }
        Grow(i, r - 1, node);
        Grow(r + 1, j, node);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] keys = input.GetProperty("keys").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        int[] frequencies = input.GetProperty("frequencies").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var best = new OptimalBinarySearchTree(keys, frequencies, t);
        best.Fill();
        best.Grow(0, keys.Length - 1);
    }
}
