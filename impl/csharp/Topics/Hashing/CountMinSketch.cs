// A Count-Min sketch: a small table of counters that says how often each item of a stream
// has occurred, never too low and seldom much too high, without storing the items.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>Counts of the items of a stream, in rows of counters. At most four rows.</summary>
public sealed class CountMinSketch
{
    private const long Prime = 2147483647; // 2^31 - 1

    // Row r hashes with ((A[r] * code + B[r]) mod Prime) mod columns: a different function for each row.
    private static readonly long[] A = [742938285, 950706376, 1226874159, 62089911];
    private static readonly long[] B = [11, 23, 37, 59];

    private readonly Tracer _t;
    private readonly int _rows;
    private readonly int _columns;
    private readonly TracedGrid _counters;
    private int[] _touched = []; // the columns marked for the last item, one in each row

    public CountMinSketch(Tracer t, int rows, int columns)
    {
        _t = t;
        _rows = rows;
        _columns = columns;
        List<string> rowNames = Enumerable.Range(0, rows).Select(row => $"h{row + 1}").ToList();
        List<string> columnNames = Enumerable.Range(0, columns).Select(column => column.ToString()).ToList();
        _counters = t.Table("counters", rowNames, columnNames); // an empty cell is a counter at zero
    }

    /// <summary>A number computed from every letter of the word, in order.</summary>
    public static long CodeOf(string word)
    {
        long h = 0;
        foreach (char letter in word)
        {
            h = (h * 31 + letter) & 0x7FFFFFFF; // keep 31 bits: the same in every language
        }
        return h;
    }

    /// <summary>The hash function of a row: which of the row's counters belongs to the word.</summary>
    public int Column(int row, string word) => (int)(((A[row] * CodeOf(word) + B[row]) % Prime) % _columns);

    /// <summary>Hash the word once for each row and mark its counter in every row.</summary>
    private int[] Locate(string word)
    {
        for (int row = 0; row < _touched.Length; row++)
        {
            _counters.Mark(row, _touched[row], "idle");
        }
        _touched = new int[_rows];
        for (int row = 0; row < _rows; row++)
        {
            _touched[row] = Column(row, word);
        }
        _t.Set("hash", $"{word}: columns {string.Join(", ", _touched)}");
        for (int row = 0; row < _rows; row++)
        {
            _counters.Mark(row, _touched[row], "active");
        }
        return _touched;
    }

    /// <summary>Count one more occurrence of the word: add one to its counter in every row.</summary>
    public void Add(string word)
    {
        int[] columns = Locate(word);
        for (int row = 0; row < _rows; row++)
        {
            _counters.Set(row, columns[row], _counters.Value(row, columns[row]) + 1);
        }
    }

    /// <summary>How often the word was added: the smallest of its counters. Never less than the truth.</summary>
    public int Estimate(string word)
    {
        int[] columns = Locate(word);
        int smallest = _counters.Get(0, columns[0]);
        string seen = smallest.ToString();
        for (int row = 1; row < _rows; row++)
        {
            int count = _counters.Get(row, columns[row]);
            seen += $", {count}";
            if (count < smallest)
            {
                smallest = count;
            }
        }
        _t.Set("estimate", $"min({seen}) = {smallest}");
        return smallest;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var sketch = new CountMinSketch(t, input.GetProperty("rows").GetInt32(), input.GetProperty("columns").GetInt32());
        var truth = new Dictionary<string, int>(); // the exact counts, which the sketch exists to avoid storing
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            string word = operation[1].GetString()!;
            if (name == "add")
            {
                sketch.Add(word);
                truth[word] = truth.GetValueOrDefault(word) + 1;
            }
            else if (name == "estimate")
            {
                int estimate = sketch.Estimate(word);
                int count = truth.GetValueOrDefault(word);
                if (estimate == count)
                {
                    t.Note($"{word}: the estimate is {estimate} and the true count is {count}: exact");
                }
                else
                {
                    t.Note($"{word}: the estimate is {estimate} and the true count is {count}: {estimate - count} too high");
                }
            }
        }
    }
}
