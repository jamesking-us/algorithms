// Square-root decomposition: cut an array into blocks of about sqrt(n) values and keep each block's sum, so that a range sum reads O(sqrt n) numbers.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Range sums with point updates over blocks of `size` values.
/// Block k covers values[k * size .. (k + 1) * size - 1] (the last block may be shorter) and
/// blocks[k] is their sum. `size` is the smallest number whose square is at least n.
/// </summary>
public sealed class SqrtDecomposition
{
    private readonly Tracer _t;
    private readonly int _n;
    private readonly int _size;
    private readonly int _count;
    private readonly TracedArray _values;
    private readonly TracedArray _blocks;
    private readonly List<int> _marked = []; // blocks the last operation marked

    public SqrtDecomposition(Tracer t, int[] values)
    {
        _t = t;
        _n = values.Length;
        _size = 1;
        while (_size * _size < _n)
        {
            _size++;
        }
        _count = (_n + _size - 1) / _size;
        _values = t.Array("values", values);
        _blocks = t.Array("blocks", new int[_count]);
        _t.Set("block size", _size);
        Build();
    }

    /// <summary>Each block's sum, one block at a time.</summary>
    private void Build()
    {
        _t.Note($"Cut {_n} values into blocks of {_size}, and add up each block");
        for (int k = 0; k < _count; k++)
        {
            (int lo, int hi) = Block(k);
            _values.Range("block", lo, hi);
            int total = 0;
            for (int i = lo; i <= hi; i++)
            {
                total += _values.Get(i);
            }
            _blocks.Set(k, total);
        }
        _values.Range("block", 0, -1);
    }

    /// <summary>The first and last positions of block k.</summary>
    private (int Lo, int Hi) Block(int k) => (k * _size, Math.Min((k + 1) * _size, _n) - 1);

    /// <summary>The sum of values[lo..hi], both ends included.</summary>
    public int RangeSum(int lo, int hi)
    {
        ClearMarks();
        _values.Range("query", lo, hi);
        int first = lo / _size;
        int last = hi / _size;
        int total = 0;
        if (first == last)
        {
            _t.Note("Both ends are in one block: add up the values one by one");
            total += AddValues(first, lo, hi);
        }
        else
        {
            total += AddValues(first, lo, Block(first).Hi);
            for (int k = first + 1; k < last; k++)
            {
                Mark(k, "path"); // a whole block inside the query: its sum is used as it is
                (int loK, int hiK) = Block(k);
                _values.Range("block", loK, hiK);
                total += _blocks.Get(k);
            }
            total += AddValues(last, Block(last).Lo, hi);
        }
        _values.Range("block", 0, -1);
        _t.Set("sum", total);
        return total;
    }

    /// <summary>Part of block k is in the query: add up just those values.</summary>
    private int AddValues(int k, int lo, int hi)
    {
        Mark(k, "active");
        _values.Range("block", lo, hi);
        int total = 0;
        for (int i = lo; i <= hi; i++)
        {
            total += _values.Get(i);
        }
        return total;
    }

    /// <summary>Set values[index]: its block's sum changes by the difference.</summary>
    public void Update(int index, int value)
    {
        ClearMarks();
        _values.Range("query", 0, -1);
        int old = _values.Get(index);
        _values.Set(index, value);
        int k = index / _size;
        Mark(k, "active");
        int blockSum = _blocks.Get(k);
        _blocks.Set(k, blockSum + value - old);
    }

    private void Mark(int k, string state)
    {
        _blocks.Mark(k, state);
        _marked.Add(k);
    }

    private void ClearMarks()
    {
        foreach (int k in _marked)
        {
            _blocks.Mark(k, "idle");
        }
        _marked.Clear();
    }

    /// <summary>The values, untraced.</summary>
    public int[] ToArray() => _values.ToArray();

    private static void Apply(SqrtDecomposition blocks, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "range_sum":
                blocks.RangeSum(operation[1].GetInt32(), operation[2].GetInt32());
                break;
            case "update":
                blocks.Update(operation[1].GetInt32(), operation[2].GetInt32());
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var blocks = new SqrtDecomposition(t, values);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(blocks, operation);
        }
    }
}
