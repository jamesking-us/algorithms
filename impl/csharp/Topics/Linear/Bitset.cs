// Bitset: a set of small integers kept as the bits of a few machine words. Adding, removing and
// testing touch one bit; union, intersection and difference combine a whole word at a time.
using System.Numerics;
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// Three sets of the integers 0 to universe-1: A, B and C, the result of combining A and B.
/// Each set is <c>Words</c> rows of the table, one per word. Element x lives in word x / Word, at bit
/// x % Word; the row shows the word's bits, the highest on the left, and then the word as a number.
/// </summary>
public sealed class Bitset
{
    public const int Word = 8; // bits per word: 64 on a real machine, 8 here so that every bit fits on screen
    private const int ValueColumn = Word; // the table's last column holds each word as a number
    private static readonly string[] Names = ["A", "B", "C"];

    private readonly Tracer _t;
    private readonly TracedGrid _table;
    private readonly List<(int Row, int Column)> _marked = [];

    /// <summary>The number of words in each set.</summary>
    public int Words { get; }

    public Bitset(Tracer t, int universe, IReadOnlyList<int> a, IReadOnlyList<int> b)
    {
        _t = t;
        Words = (universe + Word - 1) / Word;
        // The starting words, worked out before the table is drawn.
        int[] words = new int[3 * Words];
        foreach (int x in a)
        {
            words[RowOf(0, x / Word)] |= 1 << (x % Word);
        }
        foreach (int x in b)
        {
            words[RowOf(1, x / Word)] |= 1 << (x % Word);
        }
        var values = new List<int?[]>();
        foreach (int word in words)
        {
            int?[] cells = new int?[Word + 1];
            for (int bit = Word - 1; bit >= 0; bit--)
            {
                cells[Column(bit)] = ((word >> bit) & 1) == 1 ? 1 : null;
            }
            cells[ValueColumn] = word;
            values.Add(cells);
        }
        string[] rows = [.. Names.SelectMany(name => Enumerable.Range(0, Words).Select(w => $"{name} word {w}"))];
        string[] columns = [.. Enumerable.Range(0, Word).Reverse().Select(bit => bit.ToString()), "value"];
        _table = t.Grid("bits", JsonSerializer.SerializeToElement(new { values, row_labels = rows, col_labels = columns }));
    }

    private int RowOf(int s, int w) => s * Words + w;

    private static int Column(int bit) => Word - 1 - bit;

    /// <summary>Write a word back, and show each bit that changed.</summary>
    private void Store(int row, int word)
    {
        int old = _table.Value(row, ValueColumn);
        _table.Set(row, ValueColumn, word);
        for (int bit = 0; bit < Word; bit++)
        {
            int mask = 1 << bit;
            if ((old & mask) != (word & mask))
            {
                if ((word & mask) != 0)
                {
                    _table.Set(row, Column(bit), 1);
                }
                else
                {
                    _table.Clear(row, Column(bit));
                }
            }
        }
    }

    private void Mark(int row, int bit, string state)
    {
        _table.Mark(row, Column(bit), state);
        _marked.Add((row, Column(bit)));
    }

    public void ClearMarks()
    {
        foreach (var (row, column) in _marked)
        {
            _table.Mark(row, column, "idle");
        }
        _marked.Clear();
    }

    /// <summary>Set bit x % Word of word x / Word.</summary>
    public void Add(int s, int x)
    {
        int row = RowOf(s, x / Word);
        int word = _table.Get(row, ValueColumn);
        Store(row, word | (1 << (x % Word)));
        Mark(row, x % Word, "active");
    }

    /// <summary>Clear bit x % Word of word x / Word: AND with a mask that has every other bit set.</summary>
    public void Remove(int s, int x)
    {
        int row = RowOf(s, x / Word);
        int word = _table.Get(row, ValueColumn);
        Store(row, word & ~(1 << (x % Word)));
        Mark(row, x % Word, "active");
    }

    /// <summary>Test bit x % Word of word x / Word.</summary>
    public bool Contains(int s, int x)
    {
        int row = RowOf(s, x / Word);
        int word = _table.Get(row, ValueColumn);
        bool found = ((word >> (x % Word)) & 1) == 1;
        Mark(row, x % Word, found ? "path" : "rejected");
        return found;
    }

    /// <summary>C = A | B, A &amp; B or A &amp; ~B, one word at a time: a single instruction covers Word elements.</summary>
    public void Combine(string operation)
    {
        for (int w = 0; w < Words; w++)
        {
            int a = _table.Get(RowOf(0, w), ValueColumn);
            int b = _table.Get(RowOf(1, w), ValueColumn);
            int word = operation switch
            {
                "union" => a | b,
                "intersection" => a & b,
                _ => a & ~b,
            };
            Store(RowOf(2, w), word);
        }
    }

    /// <summary>The number of elements: in each word, clear the lowest set bit until none is left.</summary>
    public int Count(int s)
    {
        int total = 0;
        for (int w = 0; w < Words; w++)
        {
            int row = RowOf(s, w);
            int word = _table.Get(row, ValueColumn);
            while (word != 0)
            {
                int bit = BitOperations.TrailingZeroCount(word); // the number of zeros below the lowest set bit
                Mark(row, bit, "done");
                word &= word - 1; // subtracting 1 turns the lowest set bit off and the zeros below it on
                total++;
                _t.Set("count", total);
            }
        }
        return total;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Changed");
        t.Legend("path", "Present");
        t.Legend("rejected", "Absent");
        t.Legend("done", "Counted");
        int[] a = [.. input.GetProperty("a").EnumerateArray().Select(v => v.GetInt32())];
        int[] b = [.. input.GetProperty("b").EnumerateArray().Select(v => v.GetInt32())];
        var sets = new Bitset(t, input.GetProperty("universe").GetInt32(), a, b);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            sets.ClearMarks();
            string name = operation[0].GetString()!;
            if (name is "union" or "intersection" or "difference")
            {
                string symbol = name switch { "union" => "A | B", "intersection" => "A & B", _ => "A & ~B" };
                t.Note($"C = {symbol}: {sets.Words} word operations");
                sets.Combine(name);
                continue;
            }
            string setName = operation[1].GetString()!;
            int s = Array.IndexOf(Names, setName);
            switch (name)
            {
                case "add":
                    sets.Add(s, operation[2].GetInt32());
                    break;
                case "remove":
                    sets.Remove(s, operation[2].GetInt32());
                    break;
                case "contains":
                    int x = operation[2].GetInt32();
                    bool found = sets.Contains(s, x);
                    t.Note($"{x} is {(found ? "" : "not ")}in {setName}");
                    break;
                default:
                    int total = sets.Count(s);
                    t.Note($"{setName} has {total} elements");
                    break;
            }
        }
    }
}
