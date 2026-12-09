// A sparse table: the minimum of every block whose length is a power of two, so that the minimum of any range is one comparison of two overlapping blocks.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Range-minimum queries over a fixed array of integers, each answered in O(1).
/// sparse[k][i] is the minimum of the 2^k values that start at i: values[i .. i + 2^k - 1].
/// log[m] is the largest k with 2^k &lt;= m. A range of length m is covered exactly by two
/// blocks of length 2^log[m]: one that starts at its left end and one that ends at its
/// right end. They may overlap, which does not matter for a minimum.
/// </summary>
public sealed class SparseTable
{
    private readonly Tracer _t;
    private readonly int _n;
    private readonly TracedArray _values;
    private readonly TracedArray _log;
    private readonly int _levels;
    private readonly TracedGrid _sparse;
    private readonly List<(int K, int I)> _marked = []; // cells the last query marked

    public SparseTable(Tracer t, int[] values)
    {
        _t = t;
        _n = values.Length;
        _values = t.Array("values", values);
        _log = t.Array("log", new int[_n + 1]);
        _levels = BuildLog();
        var rows = Enumerable.Range(0, _levels).Select(k => $"len {1 << k}").ToList();
        _sparse = t.Table("sparse", rows, Enumerable.Range(0, _n).Select(i => i.ToString()).ToList());
        t.Legend("path", "Block used");
        BuildTable();
    }

    /// <summary>
    /// log[1] = 0, and halving a length takes one off its logarithm: log[m] = log[m / 2] + 1.
    /// Returns the number of rows the table needs: one for each block length 1, 2, 4, ... up to n.
    /// </summary>
    private int BuildLog()
    {
        _log.Mark(0, "rejected"); // no range has length 0
        _t.Note("The log table: log[m] is the largest k with 2^k <= m");
        for (int m = 2; m <= _n; m++)
        {
            int half = _log.Get(m / 2);
            _log.Set(m, half + 1);
        }
        return _log.Peek(_n) + 1;
    }

    /// <summary>Row 0 is the values. Each block of row k is two neighbouring blocks of row k - 1.</summary>
    private void BuildTable()
    {
        _t.Note("Row len 1: a block of one value is its own minimum");
        for (int i = 0; i < _n; i++)
        {
            _sparse.Set(0, i, _values.Get(i));
        }
        for (int k = 1; k < _levels; k++)
        {
            int width = 1 << k;
            int half = width / 2;
            _t.Note($"Row len {width}: the smaller of two blocks of length {half} from the row above");
            for (int i = 0; i + width <= _n; i++)
            {
                _values.Range("block", i, i + width - 1);
                int left = _sparse.Get(k - 1, i);
                int right = _sparse.Get(k - 1, i + half);
                _sparse.Set(k, i, Math.Min(left, right));
            }
        }
        _values.Range("block", 0, -1);
    }

    /// <summary>The minimum of values[lo..hi], both ends included: two table reads, whatever the length.</summary>
    public int RangeMin(int lo, int hi)
    {
        ClearMarks();
        int length = hi - lo + 1;
        _values.Range("query", lo, hi);
        int k = _log.Get(length);
        int width = 1 << k;
        _t.Note($"Length {length}: log[{length}] = {k}, so two blocks of length {width}, "
            + $"one from {lo} and one ending at {hi}");
        _values.Range("left", lo, lo + width - 1);
        _values.Range("right", hi - width + 1, hi);
        int left = _sparse.Get(k, lo);
        Mark(k, lo);
        int right = _sparse.Get(k, hi - width + 1);
        Mark(k, hi - width + 1);
        int smallest = Math.Min(left, right);
        _t.Set("min", smallest);
        return smallest;
    }

    private void Mark(int k, int i)
    {
        _sparse.Mark(k, i, "path");
        _marked.Add((k, i));
    }

    /// <summary>Remove the marks the previous query left on the table.</summary>
    private void ClearMarks()
    {
        foreach ((int k, int i) in _marked)
        {
            _sparse.Mark(k, i, "idle");
        }
        _marked.Clear();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var table = new SparseTable(t, values);
        foreach (JsonElement query in input.GetProperty("queries").EnumerateArray())
        {
            table.RangeMin(query[0].GetInt32(), query[1].GetInt32());
        }
    }
}
