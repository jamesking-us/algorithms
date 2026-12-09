// A wavelet tree: one bit per value per level says which half of the alphabet the value is in, and counting bits answers rank and k-th smallest queries on any range in O(log sigma).
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A wavelet tree over values in 0..sigma-1, sigma a power of two, stored level by level.
/// Level 0 is the sequence. A node splits its values by one bit, the most significant first:
/// bit 0 sends a value to the left child, bit 1 to the right, keeping their order. Laid out
/// level by level, every node is a contiguous stretch of its level, with the left child's
/// values first. Row "bits d" holds each value's bit at level d, and "ones d" counts the ones
/// in "bits d" before each position, so that the ones in any stretch take two reads.
/// </summary>
public sealed class WaveletTree
{
    private readonly Tracer _t;
    private readonly int _n;
    private readonly int _levels;
    private readonly TracedGrid _table;
    private readonly List<(int Row, int Col)> _marked = []; // cells the last query marked

    public WaveletTree(Tracer t, int sigma, int[] values)
    {
        _t = t;
        _n = values.Length;
        _levels = 0;
        while ((1 << _levels) < sigma)
        {
            _levels++;
        }
        var rows = new List<string>();
        for (int d = 0; d < _levels; d++)
        {
            rows.AddRange([$"level {d}", $"bits {d}", $"ones {d}"]);
        }
        rows.Add($"level {_levels}");
        _table = t.Table("levels", rows, Enumerable.Range(0, _n + 1).Select(i => i.ToString()).ToList());
        Build(values);
    }

    /// <summary>1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st.</summary>
    public static string Ordinal(int k)
    {
        if (k % 100 >= 11 && k % 100 <= 13)
        {
            return $"{k}th";
        }
        return k + (k % 10) switch
        {
            1 => "st",
            2 => "nd",
            3 => "rd",
            _ => "th",
        };
    }

    private static int Level(int d) => 3 * d;

    private static int Bits(int d) => 3 * d + 1;

    private static int Ones(int d) => 3 * d + 2;

    private void Build(int[] values)
    {
        _t.Note("Level 0 is the sequence itself");
        for (int i = 0; i < _n; i++)
        {
            _table.Set(Level(0), i, values[i]);
        }
        var nodes = new List<(int Start, int End)> { (0, _n) };
        for (int d = 0; d < _levels; d++)
        {
            int shift = _levels - 1 - d;
            _t.Note($"Level {d}: bit {shift} of each value; 0 goes left, 1 goes right");
            _table.Set(Ones(d), 0, 0);
            int ones = 0;
            for (int i = 0; i < _n; i++)
            {
                int value = _table.Get(Level(d), i);
                int bit = (value >> shift) & 1;
                _table.Set(Bits(d), i, bit);
                ones += bit;
                _table.Set(Ones(d), i + 1, ones);
            }
            // Each node passes its 0s, then its 1s, to the next level, each group in its order.
            var children = new List<(int Start, int End)>();
            foreach (var (start, end) in nodes)
            {
                int at = start;
                for (int want = 0; want <= 1; want++)
                {
                    int first = at;
                    for (int i = start; i < end; i++)
                    {
                        if (_table.Value(Bits(d), i) == want)
                        {
                            _table.Set(Level(d + 1), at, _table.Value(Level(d), i));
                            at++;
                        }
                    }
                    children.Add((first, at));
                }
            }
            nodes = children;
        }
        _t.Note($"Level {_levels} holds the values in sorted order");
    }

    /// <summary>The k-th smallest (k from 1) of values[lo..hi]: go left if the range has at least k zeros.</summary>
    public int KthSmallest(int lo, int hi, int k)
    {
        ClearMarks();
        _t.Note($"The {Ordinal(k)} smallest of positions {lo} to {hi}");
        int l = lo, r = hi + 1; // the range, as positions start <= l <= r <= end in the current node
        int start = 0, end = _n;
        int value = 0;
        for (int d = 0; d < _levels; d++)
        {
            MarkRange(d, l, r);
            int onesStart = _table.Get(Ones(d), start);
            int onesL = _table.Get(Ones(d), l);
            int onesR = _table.Get(Ones(d), r);
            int onesEnd = _table.Get(Ones(d), end);
            int zerosHere = (r - l) - (onesR - onesL);
            int zerosNode = (end - start) - (onesEnd - onesStart);
            if (k <= zerosHere)
            {
                _t.Note($"Level {d}: {zerosHere} of the range have bit 0, and k = {k} ≤ {zerosHere}: go left");
                l = start + (l - start) - (onesL - onesStart); // zeros before l in the node
                r = l + zerosHere;
                end = start + zerosNode;
            }
            else
            {
                _t.Note($"Level {d}: {zerosHere} of the range have bit 0, and k = {k} > {zerosHere}: skip them and go right");
                k -= zerosHere; // the zeros are all smaller
                l = start + zerosNode + (onesL - onesStart); // ones before l in the node
                r = l + (onesR - onesL);
                start += zerosNode;
                value |= 1 << (_levels - 1 - d);
            }
            _t.Set("k", k);
        }
        MarkRange(_levels, l, r, "path");
        _t.Set("answer", value);
        return value;
    }

    /// <summary>How many times c occurs in values[lo..hi]: follow c's bits down, keeping the part of the range that matches.</summary>
    public int Rank(int c, int lo, int hi)
    {
        ClearMarks();
        _t.Note($"How many {c}s in positions {lo} to {hi}");
        int l = lo, r = hi + 1;
        int start = 0, end = _n;
        for (int d = 0; d < _levels; d++)
        {
            MarkRange(d, l, r);
            int bit = (c >> (_levels - 1 - d)) & 1;
            int onesStart = _table.Get(Ones(d), start);
            int onesL = _table.Get(Ones(d), l);
            int onesR = _table.Get(Ones(d), r);
            int onesEnd = _table.Get(Ones(d), end);
            int zerosNode = (end - start) - (onesEnd - onesStart);
            _t.Note($"Bit {_levels - 1 - d} of {c} is {bit}: keep the part of the range with bit {bit}");
            if (bit == 0)
            {
                l = start + (l - start) - (onesL - onesStart);
                r = start + (r - start) - (onesR - onesStart);
                end = start + zerosNode;
            }
            else
            {
                l = start + zerosNode + (onesL - onesStart);
                r = start + zerosNode + (onesR - onesStart);
                start += zerosNode;
            }
            _t.Set("count", r - l);
        }
        MarkRange(_levels, l, r, "path");
        _t.Set("answer", r - l);
        return r - l;
    }

    /// <summary>Mark positions l..r-1 of level d: where the query's values are at this level.</summary>
    private void MarkRange(int d, int l, int r, string state = "active")
    {
        for (int i = l; i < r; i++)
        {
            _table.Mark(Level(d), i, state);
            _marked.Add((Level(d), i));
        }
    }

    private void ClearMarks()
    {
        foreach (var (row, col) in _marked)
        {
            _table.Mark(row, col, "idle");
        }
        _marked.Clear();
    }

    private static void Apply(WaveletTree tree, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "kth_smallest":
                tree.KthSmallest(operation[1].GetInt32(), operation[2].GetInt32(), operation[3].GetInt32());
                break;
            case "rank":
                tree.Rank(operation[1].GetInt32(), operation[2].GetInt32(), operation[3].GetInt32());
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var tree = new WaveletTree(t, input.GetProperty("sigma").GetInt32(), values);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(tree, operation);
        }
    }
}
