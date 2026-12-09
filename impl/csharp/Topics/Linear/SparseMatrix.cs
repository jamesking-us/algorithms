// Sparse matrix in compressed sparse row (CSR) form: only the nonzero entries are stored, row by
// row, in two arrays, with a third saying where each row starts. Built from (row, column, value)
// triples in any order with a counting pass, it gives a row's entries and a matrix-vector product
// in time proportional to the entries, not to the size of the matrix.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// Row r's entries are values[rowStart[r] .. rowStart[r+1]-1], in the columns given by the same
/// slots of <c>columns</c>. rowStart has one slot more than there are rows; its last slot is the count.
/// </summary>
public sealed class SparseMatrix
{
    private readonly Tracer _t;
    private readonly int _rows;
    private readonly TracedGrid _matrix; // the dense picture of the matrix, for showing which entry is touched
    private readonly TracedArray _rowStart;
    private readonly TracedArray _columns;
    private readonly TracedArray _values;

    public SparseMatrix(Tracer t, int rows, IReadOnlyList<(int R, int C, int V)> triples, TracedGrid matrix)
    {
        _t = t;
        _rows = rows;
        _matrix = matrix;
        _rowStart = t.Array("row start", new int[rows + 1]);
        _columns = t.Array("columns", new int[triples.Count]);
        _values = t.Array("values", new int[triples.Count]);
        Build(triples);
    }

    /// <summary>A counting sort of the triples by row.</summary>
    private void Build(IReadOnlyList<(int R, int C, int V)> triples)
    {
        // 1. Count the entries in each row, one slot to the right.
        _t.Note("Count the entries in each row");
        foreach (var (r, _, _) in triples)
        {
            int n = _rowStart.Get(r + 1);
            _rowStart.Set(r + 1, n + 1);
        }
        // 2. Running totals: now rowStart[r] is where row r begins.
        _t.Note("Add up the counts: each row starts where the rows above it end");
        for (int r = 1; r <= _rows; r++)
        {
            int before = _rowStart.Get(r - 1);
            int here = _rowStart.Get(r);
            _rowStart.Set(r, before + here);
        }
        // 3. Drop each triple into the next free slot of its row, using rowStart[r] as the cursor.
        _t.Note("Place each entry in the next free slot of its row");
        foreach (var (r, c, v) in triples)
        {
            _matrix.Mark(r, c, "active");
            int k = _rowStart.Get(r);
            _columns.Set(k, c);
            _values.Set(k, v);
            _rowStart.Set(r, k + 1);
            _matrix.Mark(r, c, "done");
        }
        // 4. Each cursor has moved to where the next row starts: shift them back by one row.
        _t.Note("Each cursor now points where the next row starts: shift them back by one");
        for (int r = _rows; r > 0; r--)
        {
            int start = _rowStart.Get(r - 1);
            _rowStart.Set(r, start);
        }
        _rowStart.Set(0, 0);
    }

    /// <summary>The (column, value) entries of row r, read straight from its slots.</summary>
    public List<(int Column, int Value)> Row(int r)
    {
        int start = _rowStart.Get(r);
        int end = _rowStart.Get(r + 1);
        _columns.Range("row", start, end - 1);
        _values.Range("row", start, end - 1);
        var entries = new List<(int, int)>();
        for (int k = start; k < end; k++)
        {
            int c = _columns.Get(k);
            int v = _values.Get(k);
            _matrix.Mark(r, c, "path");
            entries.Add((c, v));
        }
        return entries;
    }

    /// <summary>y = A x: each row's sum runs over that row's stored entries only.</summary>
    public void Multiply(TracedArray x, TracedArray y)
    {
        for (int r = 0; r < _rows; r++)
        {
            int start = _rowStart.Get(r);
            int end = _rowStart.Get(r + 1);
            _columns.Range("row", start, end - 1);
            _values.Range("row", start, end - 1);
            int total = 0;
            _t.Set("sum", total);
            for (int k = start; k < end; k++)
            {
                int c = _columns.Get(k);
                int v = _values.Get(k);
                int xc = x.Get(c);
                _matrix.Mark(r, c, "active");
                total += v * xc;
                _t.Set("sum", total);
                _matrix.Mark(r, c, "done");
            }
            y.Set(r, total);
        }
        _columns.Range("row", 0, -1);
        _values.Range("row", 0, -1);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int rows = input.GetProperty("rows").GetInt32();
        int cols = input.GetProperty("cols").GetInt32();
        List<(int R, int C, int V)> triples = [.. input.GetProperty("triples").EnumerateArray()
            .Select(triple => (triple[0].GetInt32(), triple[1].GetInt32(), triple[2].GetInt32()))];
        int?[][] dense = [.. Enumerable.Range(0, rows).Select(_ => new int?[cols])];
        foreach (var (r, c, v) in triples)
        {
            dense[r][c] = v;
        }
        TracedGrid matrix = t.Grid("matrix", JsonSerializer.SerializeToElement(new
        {
            values = dense,
            row_labels = Enumerable.Range(0, rows).Select(r => r.ToString()),
            col_labels = Enumerable.Range(0, cols).Select(c => c.ToString()),
        }));
        t.Set("entries", triples.Count);
        var csr = new SparseMatrix(t, rows, triples, matrix);
        TracedArray? x = null;
        TracedArray? y = null;
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            if (operation[0].GetString() == "row")
            {
                int r = operation[1].GetInt32();
                List<(int Column, int Value)> entries = csr.Row(r);
                if (entries.Count > 0)
                {
                    t.Note($"Row {r}: " + string.Join(", ", entries.Select(e => $"{e.Value} in column {e.Column}")));
                }
                else
                {
                    t.Note($"Row {r} is empty: it starts where it ends");
                }
            }
            else
            {
                if (x is null || y is null)
                {
                    x = t.Array("x", input.GetProperty("vector"));
                    y = t.Array("y", new int[rows]);
                }
                csr.Multiply(x, y);
            }
        }
    }
}
