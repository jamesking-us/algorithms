// A Fenwick tree (binary indexed tree): prefix sums and point updates in O(log n), in one plain array.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Prefix sums over values[1..n], with point updates. Index 0 is not used.
/// tree[i] holds the sum of a block of values that ends at i. The block is as long as the
/// lowest set bit of i is worth, <c>i &amp; -i</c>: tree[6] covers values[5..6], tree[8] covers values[1..8].
/// </summary>
public sealed class FenwickTree
{
    private readonly Tracer _t;
    private readonly int _n;
    private readonly int _digits; // binary digits needed to write any index
    private readonly TracedArray _values;
    private readonly TracedArray _tree;
    private readonly List<int> _marked = []; // tree cells the last operation marked
    private bool _queryShown;

    public FenwickTree(Tracer t, int[] values)
    {
        _t = t;
        _n = values.Length;
        _digits = Math.Max(1, Convert.ToString(_n, 2).Length);
        _values = t.Array("values", values.Prepend(0));
        _tree = t.Array("tree", new int[_n + 1]);
        _values.Mark(0, "rejected");
        _tree.Mark(0, "rejected");
        Build();
    }

    /// <summary>
    /// Start every cell with its own value, then add each finished cell into the next cell that covers it.
    /// </summary>
    private void Build()
    {
        _t.Note("Build: every cell starts with its own value");
        for (int i = 1; i <= _n; i++)
        {
            _tree.Set(i, _values.Get(i));
        }
        _t.Note("Then each cell, in order, is added into the next longer block that contains it");
        for (int i = 1; i <= _n; i++)
        {
            ShowBlock(i);
            int parent = i + (i & -i);
            if (parent <= _n)
            {
                int blockSum = _tree.Get(i);
                _tree.Set(parent, _tree.Get(parent) + blockSum);
            }
        }
    }

    /// <summary>The sum of values[1..i].</summary>
    public int PrefixSum(int i)
    {
        ClearMarks();
        _values.Range("query", 1, i);
        _queryShown = true;
        int total = Prefix(i, "path");
        _t.Set("sum", total);
        return total;
    }

    /// <summary>The sum of values[lo..hi]: the prefix sum up to hi, less the prefix sum up to lo - 1.</summary>
    public int RangeSum(int lo, int hi)
    {
        ClearMarks();
        _values.Range("query", lo, hi);
        _queryShown = true;
        int upper = Prefix(hi, "path");
        int lower = Prefix(lo - 1, "rejected");
        _t.Set("sum", $"{upper} - {lower} = {upper - lower}");
        return upper - lower;
    }

    /// <summary>Add up the blocks that tile values[1..i], from the one ending at i back to the start.</summary>
    private int Prefix(int i, string state)
    {
        int total = 0;
        while (i > 0)
        {
            ShowBlock(i);
            total += _tree.Get(i);
            Mark(i, state);
            i -= i & -i; // drop the lowest set bit: the block that ends where this one begins
        }
        return total;
    }

    /// <summary>Add delta to values[i], and to every tree cell whose block contains i.</summary>
    public void Add(int i, int delta)
    {
        ClearMarks();
        if (_queryShown)
        {
            _values.Range("query", 0, -1);
            _queryShown = false;
        }
        _values.Set(i, _values.Get(i) + delta);
        while (i <= _n)
        {
            ShowBlock(i);
            _tree.Set(i, _tree.Get(i) + delta);
            Mark(i, "active");
            i += i & -i; // add the lowest set bit: the next longer block that contains this one
        }
    }

    /// <summary>Show i in binary and the block of values that tree[i] covers.</summary>
    private void ShowBlock(int i)
    {
        int low = i & -i;
        _t.Set("i", $"{i} (binary {Binary(i, _digits)}), lowest set bit {low}");
        _values.Range("block", i - low + 1, i);
    }

    private void Mark(int i, string state)
    {
        _tree.Mark(i, state);
        _marked.Add(i);
    }

    /// <summary>Remove the marks the previous operation left on the tree.</summary>
    private void ClearMarks()
    {
        foreach (int i in _marked)
        {
            _tree.Mark(i, "idle");
        }
        _marked.Clear();
    }

    /// <summary>The values, without the unused slot 0, untraced.</summary>
    public int[] ToArray() => _values.ToArray()[1..];

    /// <summary>i written in binary, with leading zeros up to `digits` digits.</summary>
    public static string Binary(int i, int digits) => Convert.ToString(i, 2).PadLeft(digits, '0');

    private static void Apply(FenwickTree tree, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "prefix_sum":
                tree.PrefixSum(operation[1].GetInt32());
                break;
            case "range_sum":
                tree.RangeSum(operation[1].GetInt32(), operation[2].GetInt32());
                break;
            case "add":
                tree.Add(operation[1].GetInt32(), operation[2].GetInt32());
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var tree = new FenwickTree(t, values);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(tree, operation);
        }
    }
}
