using System.Collections;
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.Json;

namespace Algoviz;

/// <summary>
/// Writes trace events (spec/trace-v1.md) to a stream. Algorithms never build events by
/// hand: they use the traced structures created by <see cref="Array"/>, <see cref="Graph"/>,
/// <see cref="Queue"/> and <see cref="Stack"/>, which behave like ordinary containers and
/// record what is done to them. <see cref="None"/> records nothing.
/// </summary>
public sealed class Tracer(TextWriter? output)
{
    public static Tracer None() => new(null);

    private bool _paused;

    public bool Enabled => output is not null;

    /// <summary>Stop recording until <see cref="Resume"/>. The algorithm runs on; its steps are just not shown.</summary>
    public void Pause() => _paused = true;

    public void Resume() => _paused = false;

    /// <summary>Show a caption.</summary>
    public void Note(string text, [CallerLineNumber] int line = 0) => Emit("note", line, ("text", text));

    /// <summary>Call a mark state by another name in the legend and captions, e.g. "done" -> "Alive".</summary>
    public void Legend(string state, string name, [CallerLineNumber] int line = 0) =>
        Emit("legend", line, ("state", state), ("name", name));

    /// <summary>Show a named variable. A null value removes it.</summary>
    public void Set(string name, object? value, [CallerLineNumber] int line = 0) =>
        Emit("var", line, ("name", name), ("value", value));

    /// <summary>Push a frame on the displayed call stack.</summary>
    public void Enter(string name, (string Key, object? Value)[]? args = null, [CallerLineNumber] int line = 0) =>
        Emit("call", line, ("name", name), ("args", args ?? []));

    /// <summary>Pop the top frame of the displayed call stack.</summary>
    public void Exit([CallerLineNumber] int line = 0) => Emit("return", line);

    /// <summary>An array. Layout "heap" also draws it as the binary tree a heap stores in it.</summary>
    public TracedArray Array(string id, JsonElement values, string layout = "bars", [CallerLineNumber] int line = 0) =>
        new(this, id, values.EnumerateArray().Select(v => v.GetInt32()).ToArray(), layout, line);

    public TracedArray Array(string id, IEnumerable<int> values, string layout = "bars", [CallerLineNumber] int line = 0) =>
        new(this, id, values.ToArray(), layout, line);

    /// <summary>An array whose elements carry short names, drawn under the bars in place of the index.</summary>
    public TracedArray LabelledArray(string id, IEnumerable<int> values, IReadOnlyList<string> labels,
        [CallerLineNumber] int line = 0) => new(this, id, values.ToArray(), labels, line);

    public TracedGraph Graph(string id, JsonElement spec, [CallerLineNumber] int line = 0) => new(this, id, spec, null, line);

    /// <summary>A graph drawn in layers: <paramref name="layout"/> "layers" (left to right) or "layers-down" (top to bottom).</summary>
    public TracedGraph Graph(string id, JsonElement spec, string layout, [CallerLineNumber] int line = 0) =>
        new(this, id, spec, layout, line);

    /// <summary>A graph with no nodes yet, to be grown with AddNode and AddEdge.</summary>
    public TracedGraph EmptyGraph(string id, bool directed, string? layout = null, [CallerLineNumber] int line = 0)
    {
        using var spec = JsonDocument.Parse(directed ? """{"directed":true,"nodes":[],"edges":[]}""" : """{"directed":false,"nodes":[],"edges":[]}""");
        return new(this, id, spec.RootElement, layout, line);
    }

    /// <summary>A grid from the standard input shape: a map ("cells") or a table ("values").</summary>
    public TracedGrid Grid(string id, JsonElement spec, [CallerLineNumber] int line = 0) => new(this, id, spec, line);

    /// <summary>An empty table with one row and one column per label.</summary>
    public TracedGrid Table(string id, IReadOnlyList<string> rowLabels, IReadOnlyList<string> colLabels,
        [CallerLineNumber] int line = 0) => new(this, id, rowLabels, colLabels, line);

    /// <summary>A hash table of <paramref name="count"/> empty buckets.</summary>
    public TracedBuckets Buckets(string id, int count, [CallerLineNumber] int line = 0) => new(this, id, count, null, line);

    /// <summary>Buckets headed by <paramref name="labels"/> rather than 0, 1, 2, ...</summary>
    public TracedBuckets Buckets(string id, int count, IReadOnlyList<string> labels, [CallerLineNumber] int line = 0) =>
        new(this, id, count, labels, line);

    /// <summary>A pool of linked nodes drawn as a "list" or as a "tree".</summary>
    public TracedNodes Nodes(string id, string layout, [CallerLineNumber] int line = 0) => new(this, id, layout, line);

    /// <summary>Points in two dimensions. <paramref name="spec"/> gives x_min, x_max, y_min and y_max.</summary>
    public TracedPlane Plane(string id, JsonElement spec, [CallerLineNumber] int line = 0) => new(this, id, spec, line);

    /// <summary>Pegs with discs of sizes 1 to <paramref name="discs"/> stacked on the first, largest at the bottom.</summary>
    public TracedPegs Pegs(string id, IEnumerable<string> names, int discs, [CallerLineNumber] int line = 0) =>
        new(this, id, names.ToArray(), discs, line);

    /// <summary>A string, drawn as a row of character tiles.</summary>
    public TracedText Text(string id, string text, [CallerLineNumber] int line = 0) => new(this, id, text, line);

    /// <summary>
    /// A line chart with the named series. <paramref name="logY"/> draws the vertical axis on a logarithmic
    /// scale, <paramref name="yMin"/> and <paramref name="yMax"/> fix it instead of fitting it to the data,
    /// and the series named in <paramref name="steps"/> are drawn as step functions.
    /// </summary>
    public TracedPlot Plot(string id, IEnumerable<string> series, string? xLabel = null, string? yLabel = null,
        bool logY = false, double? yMin = null, double? yMax = null, IEnumerable<string>? steps = null,
        [CallerLineNumber] int line = 0) => new(this, id, series, xLabel, yLabel, logY, yMin, yMax, steps, line);

    /// <summary>A picture of a layered neural network. <paramref name="layers"/> gives the number of neurons in each layer.</summary>
    public TracedNet Net(string id, IEnumerable<int> layers, IEnumerable<string>? inputs = null,
        IEnumerable<string>? outputs = null, [CallerLineNumber] int line = 0) => new(this, id, layers, inputs, outputs, line);

    public TracedQueue Queue(string id, string? of = null, [CallerLineNumber] int line = 0) => new(this, id, of, line);

    public TracedStack Stack(string id, string? of = null, [CallerLineNumber] int line = 0) => new(this, id, of, line);

    /// <summary>A stack of short strings, such as operators or brackets.</summary>
    public TracedSymbolStack SymbolStack(string id, [CallerLineNumber] int line = 0) => new(this, id, line);

    public TracedPriorityQueue PriorityQueue(string id, string? of = null, [CallerLineNumber] int line = 0) =>
        new(this, id, of, line);

    public TracedList List(string id, string? of = null, [CallerLineNumber] int line = 0) => new(this, id, of, line);

    /// <summary>A queue of short strings, such as process names or words.</summary>
    public TracedSymbolQueue SymbolQueue(string id, [CallerLineNumber] int line = 0) => new(this, id, line);

    /// <summary>A growing list of short strings.</summary>
    public TracedSymbolList SymbolList(string id, [CallerLineNumber] int line = 0) => new(this, id, line);

    /// <summary>A priority queue of short strings. Ties go to the string that comes first by character code.</summary>
    public TracedSymbolPriorityQueue SymbolPriorityQueue(string id, [CallerLineNumber] int line = 0) => new(this, id, line);

    public void Header(string topic, string input)
    {
        if (output is null) return;
        var json = new StringBuilder();
        WriteValue(json, new (string, object?)[] { ("trace", 1), ("topic", topic), ("input", input), ("lang", "csharp") });
        output.WriteLine(json.ToString());
    }

    public void Emit(string op, int line, params (string Key, object? Value)[] fields)
    {
        if (output is null || _paused) return;
        var json = new StringBuilder();
        (string, object?)[] members = [("op", op), .. fields, ("line", line)];
        WriteValue(json, members);
        output.Write(json.Append('\n').ToString());
    }

    private static void WriteValue(StringBuilder json, object? value)
    {
        switch (value)
        {
            case null: json.Append("null"); break;
            case bool b: json.Append(b ? "true" : "false"); break;
            case int i: json.Append(i.ToString(CultureInfo.InvariantCulture)); break;
            case long l: json.Append(l.ToString(CultureInfo.InvariantCulture)); break;
            case double d: json.Append(d.ToString("R", CultureInfo.InvariantCulture)); break;
            case string s: json.Append(JsonSerializer.Serialize(s)); break;
            // Written out afresh, on one line: the raw text of an input file may span several.
            case JsonElement element: json.Append(JsonSerializer.Serialize(element)); break;
            case ValueTuple<string, object?>[] members:
                json.Append('{');
                for (int k = 0; k < members.Length; k++)
                {
                    if (k > 0) json.Append(',');
                    json.Append(JsonSerializer.Serialize(members[k].Item1)).Append(':');
                    WriteValue(json, members[k].Item2);
                }
                json.Append('}');
                break;
            case IEnumerable items:
                json.Append('[');
                bool first = true;
                foreach (object? item in items)
                {
                    if (!first) json.Append(',');
                    first = false;
                    WriteValue(json, item);
                }
                json.Append(']');
                break;
            default: throw new ArgumentException($"cannot trace a value of type {value.GetType()}");
        }
    }
}

/// <summary>A fixed-length array of integers.</summary>
public sealed class TracedArray
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly int[] _a;

    internal TracedArray(Tracer t, string id, int[] values, string layout, int line)
    {
        (_t, _id, _a) = (t, id, values);
        if (layout == "bars") _t.Emit("array.new", line, ("id", id), ("values", (int[])values.Clone()));
        else _t.Emit("array.new", line, ("id", id), ("values", (int[])values.Clone()), ("layout", layout));
    }

    internal TracedArray(Tracer t, string id, int[] values, IReadOnlyList<string> labels, int line)
    {
        (_t, _id, _a) = (t, id, values);
        if (labels.Count != values.Length) throw new ArgumentException("an array needs exactly one label per element");
        _t.Emit("array.new", line, ("id", id), ("values", (int[])values.Clone()), ("labels", labels.ToArray()));
    }

    public int Length => _a.Length;

    public int Get(int i, [CallerLineNumber] int line = 0)
    {
        _t.Emit("array.get", line, ("id", _id), ("i", i));
        return _a[i];
    }

    public void Set(int i, int value, [CallerLineNumber] int line = 0)
    {
        _a[i] = value;
        _t.Emit("array.set", line, ("id", _id), ("i", i), ("value", value));
    }

    /// <summary>Is a[i] &lt; a[j]?</summary>
    public bool Less(int i, int j, [CallerLineNumber] int line = 0)
    {
        _t.Emit("array.compare", line, ("id", _id), ("i", i), ("j", j));
        return _a[i] < _a[j];
    }

    public void Swap(int i, int j, [CallerLineNumber] int line = 0)
    {
        (_a[i], _a[j]) = (_a[j], _a[i]);
        _t.Emit("array.swap", line, ("id", _id), ("i", i), ("j", j));
    }

    public void Mark(int i, string state, [CallerLineNumber] int line = 0) =>
        _t.Emit("array.mark", line, ("id", _id), ("i", i), ("state", state));

    /// <summary>Highlight the inclusive range lo..hi. lo &gt; hi removes it.</summary>
    public void Range(string name, int lo, int hi, [CallerLineNumber] int line = 0) =>
        _t.Emit("array.range", line, ("id", _id), ("name", name), ("lo", lo), ("hi", hi));

    /// <summary>Show a named index pointer. -1 removes it.</summary>
    public void Pointer(string name, int i, [CallerLineNumber] int line = 0) =>
        _t.Emit("array.pointer", line, ("id", _id), ("name", name), ("i", i));

    /// <summary>Say how much of the array is in use: slots from size on are empty, and slots from capacity on do not exist.</summary>
    public void Extent(int size, int capacity, [CallerLineNumber] int line = 0) =>
        _t.Emit("array.extent", line, ("id", _id), ("size", size), ("capacity", capacity));

    /// <summary>Element <paramref name="i"/>, untraced.</summary>
    public int Peek(int i) => _a[i];

    /// <summary>The current contents, untraced.</summary>
    public int[] ToArray() => (int[])_a.Clone();
}

/// <summary>A graph with nodes numbered from 0, built from the standard graph input shape.</summary>
public sealed class TracedGraph
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly List<string> _labels = [];
    private readonly List<List<int>> _adj = [];
    private readonly Dictionary<(int, int), double> _weight = [];
    private readonly List<(int U, int V, double Weight)> _edges = [];

    internal TracedGraph(Tracer t, string id, JsonElement spec, string? layout, int line)
    {
        (_t, _id) = (t, id);
        Directed = spec.TryGetProperty("directed", out var directed) && directed.GetBoolean();
        var nodes = new List<object?>();
        foreach (var node in spec.GetProperty("nodes").EnumerateArray())
        {
            _labels.Add(node.GetProperty("label").GetString()!);
            _adj.Add([]);
            nodes.Add(new (string, object?)[] { ("label", _labels[^1]), ("x", Optional(node, "x")), ("y", Optional(node, "y")) });
        }
        var edges = new List<object?>();
        foreach (var edge in spec.GetProperty("edges").EnumerateArray())
        {
            int u = edge[0].GetInt32(), v = edge[1].GetInt32();
            double w = edge.GetArrayLength() > 2 ? edge[2].GetDouble() : 1;
            _edges.Add((u, v, w));
            _adj[u].Add(v);
            _weight[(u, v)] = w;
            if (!Directed)
            {
                _adj[v].Add(u);
                _weight[(v, u)] = w;
            }
            edges.Add(new object?[] { u, v, w });
        }
        if (layout is null) _t.Emit("graph.new", line, ("id", id), ("directed", Directed), ("nodes", nodes), ("edges", edges));
        else _t.Emit("graph.new", line, ("id", id), ("directed", Directed), ("nodes", nodes), ("edges", edges), ("layout", layout));
    }

    private static object? Optional(JsonElement node, string key) =>
        node.TryGetProperty(key, out var value) && value.ValueKind != JsonValueKind.Null ? value : null;

    public bool Directed { get; }

    public int Size => _labels.Count;

    public string Label(int node) => _labels[node];

    public double Weight(int u, int v) => _weight[(u, v)];

    /// <summary>All edges in input order, untraced.</summary>
    public IReadOnlyList<(int U, int V, double Weight)> Edges => _edges;

    /// <summary>Each neighbour of u in input order, recording the edge inspection as it goes.</summary>
    public IEnumerable<int> Neighbors(int u, [CallerLineNumber] int line = 0)
    {
        foreach (int v in _adj[u])
        {
            _t.Emit("graph.inspect", line, ("id", _id), ("u", u), ("v", v));
            yield return v;
        }
    }

    /// <summary>Record that edge u-v is being examined, for algorithms that walk the edge list.</summary>
    public void Inspect(int u, int v, [CallerLineNumber] int line = 0) =>
        _t.Emit("graph.inspect", line, ("id", _id), ("u", u), ("v", v));

    public void MarkNode(int node, string state, [CallerLineNumber] int line = 0) =>
        _t.Emit("graph.node", line, ("id", _id), ("node", node), ("state", state));

    public void MarkEdge(int u, int v, string state, [CallerLineNumber] int line = 0) =>
        _t.Emit("graph.edge", line, ("id", _id), ("u", u), ("v", v), ("state", state));

    /// <summary>Show a number beside a node. Null clears it.</summary>
    public void SetValue(int node, double? value, [CallerLineNumber] int line = 0) =>
        _t.Emit("graph.value", line, ("id", _id), ("node", node), ("value", value));

    /// <summary>Change the weight of edge u-v (both ways if undirected), as Weight and Edges see it.</summary>
    public void SetWeight(int u, int v, double weight, [CallerLineNumber] int line = 0)
    {
        _weight[(u, v)] = weight;
        if (!Directed) _weight[(v, u)] = weight;
        for (int k = 0; k < _edges.Count; k++)
        {
            var (a, b, _) = _edges[k];
            if ((a == u && b == v) || (!Directed && a == v && b == u))
            {
                _edges[k] = (a, b, weight);
                break;
            }
        }
        _t.Emit("graph.weight", line, ("id", _id), ("u", u), ("v", v), ("weight", weight));
    }

    /// <summary>Show text such as "3/5" on edge u-v in place of its weight. Null clears it.</summary>
    public void LabelEdge(int u, int v, string? text, [CallerLineNumber] int line = 0) =>
        _t.Emit("graph.label", line, ("id", _id), ("u", u), ("v", v), ("text", text));

    /// <summary>Add a node and return its number. <paramref name="x"/> and <paramref name="y"/> (0..1) are optional layout hints.</summary>
    public int AddNode(string label, double? x = null, double? y = null, [CallerLineNumber] int line = 0)
    {
        _labels.Add(label);
        _adj.Add([]);
        int node = _labels.Count - 1;
        _t.Emit("graph.add_node", line, ("id", _id), ("node", node), ("label", label), ("x", x), ("y", y));
        return node;
    }

    /// <summary>Add edge u-v. It comes after every existing edge in Edges and in the neighbour lists.</summary>
    public void AddEdge(int u, int v, double weight = 1, [CallerLineNumber] int line = 0)
    {
        _edges.Add((u, v, weight));
        _adj[u].Add(v);
        _weight[(u, v)] = weight;
        if (!Directed)
        {
            _adj[v].Add(u);
            _weight[(v, u)] = weight;
        }
        _t.Emit("graph.add_edge", line, ("id", _id), ("u", u), ("v", v), ("weight", weight));
    }

    /// <summary>Remove edge u-v (the first one, if there are several).</summary>
    public void RemoveEdge(int u, int v, [CallerLineNumber] int line = 0)
    {
        bool Same((int U, int V, double Weight) e) => (e.U == u && e.V == v) || (!Directed && e.U == v && e.V == u);
        int k = _edges.FindIndex(Same);
        if (k < 0) throw new ArgumentException($"there is no edge {u}-{v}");
        var (a, b, _) = _edges[k];
        _edges.RemoveAt(k);
        _adj[a].Remove(b);
        if (!Directed) _adj[b].Remove(a);
        if (!_edges.Exists(Same))
        {
            _weight.Remove((u, v));
            if (!Directed) _weight.Remove((v, u));
        }
        _t.Emit("graph.remove_edge", line, ("id", _id), ("u", u), ("v", v));
    }
}

/// <summary>A rectangle of integer cells, used as a map with walls or as a table.</summary>
public sealed class TracedGrid
{
    private static readonly (int Dr, int Dc)[] Steps = [(-1, 0), (0, 1), (1, 0), (0, -1)];
    private readonly Tracer _t;
    private readonly string _id;
    private readonly bool _labelledRows;
    private bool[,] _wall;
    private int[,] _v;
    private double[,] _real;

    internal TracedGrid(Tracer t, string id, JsonElement spec, int line)
    {
        (_t, _id) = (t, id);
        bool hasCells = spec.TryGetProperty("cells", out var cells) && cells.ValueKind == JsonValueKind.Array;
        bool hasValues = spec.TryGetProperty("values", out var values) && values.ValueKind == JsonValueKind.Array;
        object? rowLabels = Optional(spec, "row_labels"), colLabels = Optional(spec, "col_labels");
        _labelledRows = rowLabels != null;
        if (hasCells)
        {
            (Rows, Cols) = (cells.GetArrayLength(), cells[0].GetString()!.Length);
        }
        else if (hasValues)
        {
            (Rows, Cols) = (values.GetArrayLength(), values[0].GetArrayLength());
        }
        else
        {
            (Rows, Cols) = (spec.GetProperty("row_labels").GetArrayLength(), spec.GetProperty("col_labels").GetArrayLength());
        }
        _wall = new bool[Rows, Cols];
        _v = new int[Rows, Cols];
        _real = new double[Rows, Cols];
        var walls = new List<object?>();
        for (int r = 0; r < Rows; r++)
        {
            for (int c = 0; c < Cols; c++)
            {
                if (hasCells && cells[r].GetString()![c] == '#')
                {
                    _wall[r, c] = true;
                    walls.Add(new[] { r, c });
                }
                if (hasValues && values[r][c].ValueKind == JsonValueKind.Number)
                {
                    _real[r, c] = values[r][c].GetDouble();
                    _v[r, c] = values[r][c].TryGetInt32(out int whole) ? whole : (int)_real[r, c];
                }
            }
        }
        Emit(line, walls, hasValues ? values : null, rowLabels, colLabels);
    }

    internal TracedGrid(Tracer t, string id, IReadOnlyList<string> rowLabels, IReadOnlyList<string> colLabels, int line)
    {
        (_t, _id, Rows, Cols, _labelledRows) = (t, id, rowLabels.Count, colLabels.Count, true);
        _wall = new bool[Rows, Cols];
        _v = new int[Rows, Cols];
        _real = new double[Rows, Cols];
        Emit(line, new List<object?>(), null, rowLabels, colLabels);
    }

    private void Emit(int line, object walls, object? values, object? rowLabels, object? colLabels) =>
        _t.Emit("grid.new", line, ("id", _id), ("rows", Rows), ("cols", Cols), ("walls", walls), ("values", values),
            ("row_labels", rowLabels), ("col_labels", colLabels));

    private static object? Optional(JsonElement spec, string key) =>
        spec.TryGetProperty(key, out var value) && value.ValueKind != JsonValueKind.Null ? value : null;

    public int Rows { get; private set; }

    public int Cols { get; }

    /// <summary>The number of cells.</summary>
    public int Size => Rows * Cols;

    /// <summary>The single number that names cell (r, c).</summary>
    public int Cell(int r, int c) => r * Cols + c;

    public int Row(int cell) => cell / Cols;

    public int Col(int cell) => cell % Cols;

    public bool IsWall(int r, int c) => _wall[r, c];

    /// <summary>The open cells above, right of, below and left of the cell, recording each.</summary>
    public IEnumerable<int> Neighbors(int cell, [CallerLineNumber] int line = 0)
    {
        foreach (var (dr, dc) in Steps)
        {
            int r = Row(cell) + dr, c = Col(cell) + dc;
            if (r >= 0 && r < Rows && c >= 0 && c < Cols && !_wall[r, c])
            {
                _t.Emit("grid.inspect", line, ("id", _id), ("r", r), ("c", c));
                yield return Cell(r, c);
            }
        }
    }

    public int Get(int r, int c, [CallerLineNumber] int line = 0)
    {
        _t.Emit("grid.get", line, ("id", _id), ("r", r), ("c", c));
        return _v[r, c];
    }

    /// <summary>The cell's value, untraced.</summary>
    public int Value(int r, int c) => _v[r, c];

    public void Set(int r, int c, int value, [CallerLineNumber] int line = 0)
    {
        _v[r, c] = value;
        _real[r, c] = value;
        _t.Emit("grid.set", line, ("id", _id), ("r", r), ("c", c), ("value", value));
    }

    /// <summary>Show the cell empty again. Its value reads as 0.</summary>
    public void Clear(int r, int c, [CallerLineNumber] int line = 0)
    {
        _v[r, c] = 0;
        _real[r, c] = 0;
        _t.Emit("grid.set", line, ("id", _id), ("r", r), ("c", c), ("value", null));
    }

    /// <summary>Read a cell that holds a real number.</summary>
    public double GetReal(int r, int c, [CallerLineNumber] int line = 0)
    {
        _t.Emit("grid.get", line, ("id", _id), ("r", r), ("c", c));
        return _real[r, c];
    }

    /// <summary>The cell's real value, untraced.</summary>
    public double RealValue(int r, int c) => _real[r, c];

    /// <summary>Write a real number into a cell.</summary>
    /// <summary>Show a short text in a cell, such as "∞", "T" or an arrow. Its value reads as 0.</summary>
    /// <summary>Add an empty row at the bottom of a table without row labels and return its index.
    /// A table can start with no rows.</summary>
    public int AddRow([CallerLineNumber] int line = 0) => Grow(null, line);

    /// <summary>Add an empty row with this label at the bottom of a table made with row labels.</summary>
    public int AddRow(string label, [CallerLineNumber] int line = 0) => Grow(label, line);

    private int Grow(string? label, int line)
    {
        if ((label != null) != _labelledRows)
        {
            throw new InvalidOperationException("a new row needs a label exactly when the table has row labels");
        }
        _wall = Extend(_wall);
        _v = Extend(_v);
        _real = Extend(_real);
        Rows++;
        _t.Emit("grid.add_row", line, ("id", _id), ("label", label));
        return Rows - 1;
    }

    private T[,] Extend<T>(T[,] cells)
    {
        var grown = new T[Rows + 1, Cols];
        for (int r = 0; r < Rows; r++)
        {
            for (int c = 0; c < Cols; c++) grown[r, c] = cells[r, c];
        }
        return grown;
    }

    public void SetText(int r, int c, string text, [CallerLineNumber] int line = 0)
    {
        _v[r, c] = 0;
        _real[r, c] = 0;
        _t.Emit("grid.text", line, ("id", _id), ("r", r), ("c", c), ("text", text));
    }

    public void SetReal(int r, int c, double value, [CallerLineNumber] int line = 0)
    {
        _real[r, c] = value;
        _v[r, c] = (int)value;
        _t.Emit("grid.set", line, ("id", _id), ("r", r), ("c", c), ("value", value));
    }

    public void Mark(int r, int c, string state, [CallerLineNumber] int line = 0) =>
        _t.Emit("grid.mark", line, ("id", _id), ("r", r), ("c", c), ("state", state));

    public void SetCell(int cell, int value, [CallerLineNumber] int line = 0) => Set(Row(cell), Col(cell), value, line);

    public void MarkCell(int cell, string state, [CallerLineNumber] int line = 0) => Mark(Row(cell), Col(cell), state, line);
}

/// <summary>A first-in, first-out queue of integers.</summary>
public sealed class TracedQueue
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly Queue<int> _items = new();

    internal TracedQueue(Tracer t, string id, string? of, int line)
    {
        (_t, _id) = (t, id);
        _t.Emit("seq.new", line, ("id", id), ("kind", "queue"), ("of", of));
    }

    public int Count => _items.Count;

    public bool IsEmpty => _items.Count == 0;

    public int Front => _items.Peek();

    public void Push(int value, [CallerLineNumber] int line = 0)
    {
        _items.Enqueue(value);
        _t.Emit("seq.push_back", line, ("id", _id), ("value", value));
    }

    public int Pop([CallerLineNumber] int line = 0)
    {
        int value = _items.Dequeue();
        _t.Emit("seq.pop_front", line, ("id", _id));
        return value;
    }
}

/// <summary>Points in two dimensions, optionally over a scalar field such as a fitness landscape.</summary>
public sealed class TracedPlane
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly List<double> _x = [];
    private readonly List<double> _y = [];

    internal TracedPlane(Tracer t, string id, JsonElement spec, int line)
    {
        (_t, _id) = (t, id);
        XMin = spec.GetProperty("x_min").GetDouble();
        XMax = spec.GetProperty("x_max").GetDouble();
        YMin = spec.GetProperty("y_min").GetDouble();
        YMax = spec.GetProperty("y_max").GetDouble();
        _t.Emit("plane.new", line, ("id", id), ("x_min", XMin), ("x_max", XMax), ("y_min", YMin), ("y_max", YMax),
            ("x_label", Label(spec, "x_label")), ("y_label", Label(spec, "y_label")));
    }

    private static string? Label(JsonElement spec, string name) =>
        spec.TryGetProperty(name, out JsonElement value) && value.ValueKind == JsonValueKind.String ? value.GetString() : null;

    public double XMin { get; }

    public double XMax { get; }

    public double YMin { get; }

    public double YMax { get; }

    /// <summary>
    /// Show the function f(x, y) over the plane, sampled on a cols-by-rows lattice. Given <paramref name="lo"/>
    /// and <paramref name="hi"/>, colours (and heights) run over that fixed scale, so they mean the same in every
    /// field drawn, instead of being fitted to each field's own smallest and largest values.
    /// </summary>
    public void SetField(int cols, int rows, Func<double, double, double> f, bool relief = false,
        double? lo = null, double? hi = null, [CallerLineNumber] int line = 0)
    {
        if (lo.HasValue != hi.HasValue) throw new ArgumentException("a fixed scale needs both lo and hi");
        var values = new double[cols * rows];
        for (int r = 0; r < rows; r++)
        {
            double y = YMin + (YMax - YMin) * r / (rows - 1);
            for (int c = 0; c < cols; c++)
            {
                double x = XMin + (XMax - XMin) * c / (cols - 1);
                values[r * cols + c] = f(x, y);
            }
        }
        if (lo is null) _t.Emit("plane.field", line, ("id", _id), ("cols", cols), ("rows", rows), ("values", values), ("relief", relief));
        else _t.Emit("plane.field", line, ("id", _id), ("cols", cols), ("rows", rows), ("values", values), ("relief", relief),
            ("lo", lo.Value), ("hi", hi!.Value));
    }

    /// <summary>Add a point and return its number. The shape is "dot" or "diamond".</summary>
    public int Add(double x, double y, string? label = null, string shape = "dot", [CallerLineNumber] int line = 0)
    {
        _x.Add(x);
        _y.Add(y);
        int point = _x.Count - 1;
        _t.Emit("plane.add", line, ("id", _id), ("point", point), ("x", x), ("y", y), ("label", label), ("shape", shape));
        return point;
    }

    public double X(int point) => _x[point];

    public double Y(int point) => _y[point];

    public void Move(int point, double x, double y, [CallerLineNumber] int line = 0)
    {
        _x[point] = x;
        _y[point] = y;
        _t.Emit("plane.move", line, ("id", _id), ("point", point), ("x", x), ("y", y));
    }

    public void Remove(int point, [CallerLineNumber] int line = 0) =>
        _t.Emit("plane.remove", line, ("id", _id), ("points", new[] { point }));

    /// <summary>Remove several points in one step.</summary>
    public void RemoveAll(IEnumerable<int> points, [CallerLineNumber] int line = 0) =>
        _t.Emit("plane.remove", line, ("id", _id), ("points", points.ToArray()));

    public void Mark(int point, string state, [CallerLineNumber] int line = 0) =>
        _t.Emit("plane.mark", line, ("id", _id), ("points", new[] { point }), ("state", state));

    /// <summary>Give several points the same state in one step.</summary>
    public void MarkAll(IEnumerable<int> points, string state, [CallerLineNumber] int line = 0) =>
        _t.Emit("plane.mark", line, ("id", _id), ("points", points.ToArray()), ("state", state));

    /// <summary>Put the point in a numbered group, or in none with null.</summary>
    public void Group(int point, int? group, [CallerLineNumber] int line = 0) =>
        _t.Emit("plane.group", line, ("id", _id), ("point", point), ("group", group));

    /// <summary>Record that the function being optimised was evaluated at the point.</summary>
    public void Probe(int point, [CallerLineNumber] int line = 0) =>
        _t.Emit("plane.probe", line, ("id", _id), ("point", point));

    /// <summary>Record that two points are being compared, measured or combined.</summary>
    public void Pair(int a, int b, [CallerLineNumber] int line = 0) =>
        _t.Emit("plane.pair", line, ("id", _id), ("a", a), ("b", b));

    /// <summary>
    /// Draw a named line through the positions, replacing any earlier one of that name. With <paramref name="fill"/>
    /// the region it encloses is shaded in its colour; a filled path is always closed.
    /// </summary>
    public void Path(string name, IEnumerable<(double X, double Y)> points, bool closed = false, string? state = null,
        bool fill = false, [CallerLineNumber] int line = 0)
    {
        var positions = points.Select(p => new[] { p.X, p.Y }).ToArray();
        if (fill) _t.Emit("plane.path", line, ("id", _id), ("name", name), ("points", positions), ("closed", true), ("state", state), ("fill", true));
        else _t.Emit("plane.path", line, ("id", _id), ("name", name), ("points", positions), ("closed", closed), ("state", state));
    }

    /// <summary>Add one more position to the end of a named line.</summary>
    public void Extend(string name, double x, double y, [CallerLineNumber] int line = 0) =>
        _t.Emit("plane.extend", line, ("id", _id), ("name", name), ("x", x), ("y", y));
}

/// <summary>
/// A picture of a layered, fully connected neural network. The network's numbers live in the
/// algorithm's own arrays; this shows them. Layer 0 is the inputs.
/// </summary>
public sealed class TracedNet
{
    private readonly Tracer _t;
    private readonly string _id;

    internal TracedNet(Tracer t, string id, IEnumerable<int> layers, IEnumerable<string>? inputs,
        IEnumerable<string>? outputs, int line)
    {
        (_t, _id) = (t, id);
        _t.Emit("net.new", line, ("id", id), ("layers", layers.ToArray()), ("inputs", inputs?.ToArray()),
            ("outputs", outputs?.ToArray()));
    }

    /// <summary>
    /// Show the weights and biases of the connections into a layer. weights[j][i] is the weight
    /// from neuron i of the layer before to neuron j.
    /// </summary>
    public void SetWeights(int layer, IEnumerable<IEnumerable<double>> weights, IEnumerable<double> biases,
        [CallerLineNumber] int line = 0) =>
        _t.Emit("net.weights", line, ("id", _id), ("layer", layer),
            ("weights", weights.Select(row => row.ToArray()).ToArray()), ("biases", biases.ToArray()));

    /// <summary>Show the outputs of the neurons in a layer.</summary>
    public void Activate(int layer, IEnumerable<double> values, [CallerLineNumber] int line = 0) =>
        _t.Emit("net.activate", line, ("id", _id), ("layer", layer), ("values", values.ToArray()));

    /// <summary>Show the error signal at the neurons in a layer.</summary>
    public void Error(int layer, IEnumerable<double> values, [CallerLineNumber] int line = 0) =>
        _t.Emit("net.error", line, ("id", _id), ("layer", layer), ("values", values.ToArray()));

    /// <summary>Stop showing outputs and error signals, ready for the next example.</summary>
    public void Clear([CallerLineNumber] int line = 0) => _t.Emit("net.clear", line, ("id", _id));
}

/// <summary>Pegs holding discs of different sizes, as in the Tower of Hanoi.</summary>
public sealed class TracedPegs
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly List<int>[] _p;

    internal TracedPegs(Tracer t, string id, string[] names, int discs, int line)
    {
        (_t, _id) = (t, id);
        _p = names.Select(_ => new List<int>()).ToArray();
        for (int disc = discs; disc >= 1; disc--) _p[0].Add(disc);
        _t.Emit("pegs.new", line, ("id", id), ("pegs", names), ("discs", discs));
    }

    /// <summary>The number of pegs.</summary>
    public int Count => _p.Length;

    /// <summary>The number of discs on a peg.</summary>
    public int Height(int peg) => _p[peg].Count;

    /// <summary>The size of the top disc on a peg, or 0 if the peg is empty.</summary>
    public int Top(int peg) => _p[peg].Count == 0 ? 0 : _p[peg][^1];

    /// <summary>Move the top disc of one peg to the top of another. A disc may not go on a smaller one.</summary>
    public void Move(int source, int target, [CallerLineNumber] int line = 0)
    {
        if (_p[source].Count == 0) throw new InvalidOperationException("there is no disc to move");
        int disc = _p[source][^1];
        if (_p[target].Count > 0 && _p[target][^1] < disc)
            throw new InvalidOperationException("a disc may not go on a smaller one");
        _p[source].RemoveAt(_p[source].Count - 1);
        _p[target].Add(disc);
        _t.Emit("pegs.move", line, ("id", _id), ("from", source), ("to", target));
    }
}

/// <summary>A string of printable ASCII characters, drawn as a row of tiles.</summary>
public sealed class TracedText
{
    private readonly Tracer _t;
    private readonly string _id;
    private string _s;

    internal TracedText(Tracer t, string id, string text, int line)
    {
        (_t, _id, _s) = (t, id, text);
        _t.Emit("text.new", line, ("id", id), ("text", text));
    }

    public int Length => _s.Length;

    /// <summary>Character <paramref name="i"/>, recorded as a read.</summary>
    public char Get(int i, [CallerLineNumber] int line = 0)
    {
        _t.Emit("text.get", line, ("id", _id), ("i", i));
        return _s[i];
    }

    /// <summary>Character <paramref name="i"/>, untraced.</summary>
    public char Peek(int i) => _s[i];

    /// <summary>The whole string, untraced.</summary>
    public override string ToString() => _s;

    /// <summary>Is character i the same as character j of the other text? The other text may be this one.</summary>
    public bool Equal(int i, TracedText other, int j, [CallerLineNumber] int line = 0)
    {
        _t.Emit("text.compare", line, ("id", _id), ("i", i), ("other", other._id), ("j", j));
        return _s[i] == other._s[j];
    }

    /// <summary>Draw this text under another, with its first character below position <paramref name="offset"/>.</summary>
    public void Align(TracedText under, int offset, [CallerLineNumber] int line = 0) =>
        _t.Emit("text.align", line, ("id", _id), ("under", under._id), ("offset", offset));

    /// <summary>Add characters at the end.</summary>
    public void Append(string text, [CallerLineNumber] int line = 0)
    {
        _s += text;
        _t.Emit("text.append", line, ("id", _id), ("text", text));
    }

    /// <summary>Remove <paramref name="count"/> characters starting at <paramref name="i"/> and put <paramref name="text"/> in their place.</summary>
    public void Splice(int i, int count, string text, [CallerLineNumber] int line = 0)
    {
        _s = _s.Substring(0, i) + text + _s.Substring(i + count);
        _t.Emit("text.splice", line, ("id", _id), ("i", i), ("count", count), ("text", text));
    }

    /// <summary>Replace character <paramref name="i"/>.</summary>
    public void Set(int i, char c, [CallerLineNumber] int line = 0) => Splice(i, 1, c.ToString(), line);

    /// <summary>Insert characters before position <paramref name="i"/>.</summary>
    public void Insert(int i, string text, [CallerLineNumber] int line = 0) => Splice(i, 0, text, line);

    /// <summary>Remove <paramref name="count"/> characters starting at <paramref name="i"/>.</summary>
    public void Remove(int i, int count = 1, [CallerLineNumber] int line = 0) => Splice(i, count, "", line);

    /// <summary>Remove every character.</summary>
    public void Clear([CallerLineNumber] int line = 0) => Splice(0, _s.Length, "", line);

    public void Mark(int i, string state, [CallerLineNumber] int line = 0) =>
        _t.Emit("text.mark", line, ("id", _id), ("i", i), ("state", state));

    /// <summary>Highlight the inclusive range lo..hi. lo &gt; hi removes it.</summary>
    public void Range(string name, int lo, int hi, [CallerLineNumber] int line = 0) =>
        _t.Emit("text.range", line, ("id", _id), ("name", name), ("lo", lo), ("hi", hi));

    /// <summary>Show a named index pointer. -1 removes it.</summary>
    public void Pointer(string name, int i, [CallerLineNumber] int line = 0) =>
        _t.Emit("text.pointer", line, ("id", _id), ("name", name), ("i", i));
}

/// <summary>A line chart of numbers the algorithm produces as it runs.</summary>
public sealed class TracedPlot
{
    private readonly Tracer _t;
    private readonly string _id;

    internal TracedPlot(Tracer t, string id, IEnumerable<string> series, string? xLabel, string? yLabel, bool logY,
        double? yMin, double? yMax, IEnumerable<string>? steps, int line)
    {
        (_t, _id) = (t, id);
        string[] names = series.ToArray();
        var fields = new List<(string, object?)> { ("id", id), ("series", names), ("x_label", xLabel), ("y_label", yLabel) };
        if (logY) fields.Add(("y_scale", "log"));
        if (yMin.HasValue != yMax.HasValue) throw new ArgumentException("a fixed vertical range needs both yMin and yMax");
        if (yMin.HasValue)
        {
            fields.Add(("y_min", yMin.Value));
            fields.Add(("y_max", yMax!.Value));
        }
        string[] stepped = steps?.ToArray() ?? [];
        if (stepped.Length > 0)
        {
            foreach (string name in stepped)
                if (!names.Contains(name)) throw new ArgumentException($"no series named {name}");
            fields.Add(("styles", names.Select(name => stepped.Contains(name) ? "step" : "line").ToArray()));
        }
        _t.Emit("plot.new", line, [.. fields]);
    }

    public void Add(string series, double x, double y, [CallerLineNumber] int line = 0) =>
        _t.Emit("plot.add", line, ("id", _id), ("series", series), ("x", x), ("y", y));

    /// <summary>
    /// Draw a named horizontal line at height <paramref name="y"/>, such as a threshold or a target,
    /// replacing any earlier one of that name. Null removes it.
    /// </summary>
    public void Reference(string name, double? y, [CallerLineNumber] int line = 0) =>
        _t.Emit("plot.reference", line, ("id", _id), ("name", name), ("y", y));
}

/// <summary>The storage of a hash table: numbered buckets, each a list of (key, value) entries.</summary>
public sealed class TracedBuckets
{
    private readonly Tracer _t;
    private readonly string _id;
    private List<List<(int Key, int Value)>> _b;

    internal TracedBuckets(Tracer t, string id, int count, IReadOnlyList<string>? labels, int line)
    {
        (_t, _id) = (t, id);
        _b = Empty(count);
        if (labels is null)
            _t.Emit("buckets.new", line, ("id", id), ("count", count));
        else
            _t.Emit("buckets.new", line, ("id", id), ("count", count), ("labels", labels.Cast<object?>().ToList()));
    }

    private static List<List<(int Key, int Value)>> Empty(int count) =>
        Enumerable.Range(0, count).Select(_ => new List<(int Key, int Value)>()).ToList();

    /// <summary>The number of buckets.</summary>
    public int Count => _b.Count;

    /// <summary>The number of entries in a bucket.</summary>
    public int Size(int bucket) => _b[bucket].Count;

    /// <summary>Record that the bucket is being examined.</summary>
    public void Probe(int bucket, [CallerLineNumber] int line = 0) =>
        _t.Emit("buckets.probe", line, ("id", _id), ("bucket", bucket));

    /// <summary>The key of entry i in the bucket, recorded as a read.</summary>
    public int Key(int bucket, int i, [CallerLineNumber] int line = 0)
    {
        _t.Emit("buckets.read", line, ("id", _id), ("bucket", bucket), ("i", i));
        return _b[bucket][i].Key;
    }

    /// <summary>The key of entry i in the bucket, untraced.</summary>
    public int PeekKey(int bucket, int i) => _b[bucket][i].Key;

    /// <summary>The value of entry i in the bucket, untraced.</summary>
    public int Value(int bucket, int i) => _b[bucket][i].Value;

    /// <summary>Add an entry at the end of the bucket. <paramref name="label"/> is shown in place of the key.</summary>
    public void Put(int bucket, int key, int? value = null, string? label = null, [CallerLineNumber] int line = 0)
    {
        _b[bucket].Add((key, value ?? 0));
        _t.Emit("buckets.put", line, ("id", _id), ("bucket", bucket), ("key", key), ("value", value), ("label", label));
    }

    public void SetValue(int bucket, int i, int value, [CallerLineNumber] int line = 0)
    {
        _b[bucket][i] = (_b[bucket][i].Key, value);
        _t.Emit("buckets.value", line, ("id", _id), ("bucket", bucket), ("i", i), ("value", value));
    }

    public void Remove(int bucket, int i, [CallerLineNumber] int line = 0)
    {
        _b[bucket].RemoveAt(i);
        _t.Emit("buckets.remove", line, ("id", _id), ("bucket", bucket), ("i", i));
    }

    public void Mark(int bucket, string state, [CallerLineNumber] int line = 0) =>
        _t.Emit("buckets.mark", line, ("id", _id), ("bucket", bucket), ("state", state));

    /// <summary>Replace the table with <paramref name="count"/> empty buckets. Save the entries first.</summary>
    public void Resize(int count, [CallerLineNumber] int line = 0)
    {
        _b = Empty(count);
        _t.Emit("buckets.resize", line, ("id", _id), ("count", count));
    }
}

/// <summary>One node of a linked structure. Create nodes with <see cref="TracedNodes.Create"/>.</summary>
public sealed class TracedNode
{
    private readonly Tracer _t;
    private readonly string _pool;
    private readonly Dictionary<string, TracedNode?> _links = [];
    private int _value;

    internal TracedNode(Tracer t, string pool, int id, int value)
    {
        (_t, _pool, Id, _value) = (t, pool, id, value);
    }

    /// <summary>The node's number, in order of creation.</summary>
    public int Id { get; }

    public int Value([CallerLineNumber] int line = 0)
    {
        _t.Emit("nodes.read", line, ("id", _pool), ("node", Id));
        return _value;
    }

    public void SetValue(int value, [CallerLineNumber] int line = 0)
    {
        _value = value;
        _t.Emit("nodes.value", line, ("id", _pool), ("node", Id), ("value", value));
    }

    /// <summary>The node's value, untraced.</summary>
    public int Peek() => _value;

    /// <summary>The node that link <paramref name="field"/> points to, or null.</summary>
    public TracedNode? Child(string field) => _links.GetValueOrDefault(field);

    public void SetChild(string field, TracedNode? node, [CallerLineNumber] int line = 0)
    {
        _links[field] = node;
        _t.Emit("nodes.link", line, ("id", _pool), ("node", Id), ("field", field), ("to", node?.Id));
    }

    public TracedNode? Next => Child("next");
    public TracedNode? Prev => Child("prev");
    public TracedNode? Left => Child("left");
    public TracedNode? Right => Child("right");
    public TracedNode? Parent => Child("parent");

    public void SetNext(TracedNode? node, [CallerLineNumber] int line = 0) => SetChild("next", node, line);
    public void SetPrev(TracedNode? node, [CallerLineNumber] int line = 0) => SetChild("prev", node, line);
    public void SetLeft(TracedNode? node, [CallerLineNumber] int line = 0) => SetChild("left", node, line);
    public void SetRight(TracedNode? node, [CallerLineNumber] int line = 0) => SetChild("right", node, line);
    public void SetParent(TracedNode? node, [CallerLineNumber] int line = 0) => SetChild("parent", node, line);

    public void Mark(string state, [CallerLineNumber] int line = 0) =>
        _t.Emit("nodes.mark", line, ("id", _pool), ("node", Id), ("state", state));

    /// <summary>Show a few characters beside the node: a height, a bound, a count. An empty string removes them.</summary>
    public void Note(string text, [CallerLineNumber] int line = 0) =>
        _t.Emit("nodes.note", line, ("id", _pool), ("node", Id), ("text", text));

    // A node that holds several keys in order, and a child between each two of them: a B-tree node.

    internal List<int> KeyList = [];
    private List<TracedNode> _children = [];

    public int KeyCount => KeyList.Count;

    /// <summary>Read key <paramref name="i"/> of a node created with <c>CreateKeys</c>.</summary>
    public int Key(int i, [CallerLineNumber] int line = 0)
    {
        _t.Emit("nodes.read", line, ("id", _pool), ("node", Id), ("i", i));
        return KeyList[i];
    }

    /// <summary>Key <paramref name="i"/>, untraced.</summary>
    public int PeekKey(int i) => KeyList[i];

    /// <summary>A copy of the node's keys, untraced.</summary>
    public List<int> Keys() => [.. KeyList];

    /// <summary>Replace the node's keys.</summary>
    public void SetKeys(IEnumerable<int> keys, [CallerLineNumber] int line = 0)
    {
        KeyList = [.. keys];
        _t.Emit("nodes.keys", line, ("id", _pool), ("node", Id), ("keys", KeyList.ToArray()));
    }

    public int ChildCount => _children.Count;

    /// <summary>Child <paramref name="i"/> in order. Following a link is not recorded.</summary>
    public TracedNode ChildAt(int i) => _children[i];

    /// <summary>A copy of the node's ordered children, untraced.</summary>
    public List<TracedNode> Children() => [.. _children];

    /// <summary>Replace the node's ordered children. An empty list makes it a leaf.</summary>
    public void SetChildren(IEnumerable<TracedNode> children, [CallerLineNumber] int line = 0)
    {
        _children = [.. children];
        _t.Emit("nodes.children", line, ("id", _pool), ("node", Id), ("children", _children.Select(child => child.Id).ToArray()));
    }

    /// <summary>Paint the node "red" or "black", as a red-black tree does. An empty string removes the paint.</summary>
    public void Colour(string colour, [CallerLineNumber] int line = 0) =>
        _t.Emit("nodes.colour", line, ("id", _pool), ("node", Id), ("colour", colour));
}

/// <summary>A pool of separately allocated nodes joined by links: a linked list or a tree.</summary>
public sealed class TracedNodes
{
    private readonly Tracer _t;
    private readonly string _id;
    private int _count;

    internal TracedNodes(Tracer t, string id, string layout, int line)
    {
        (_t, _id) = (t, id);
        _t.Emit("nodes.new", line, ("id", id), ("layout", layout));
    }

    /// <summary>Allocate a node. <paramref name="label"/> is shown instead of the value if given.</summary>
    public TracedNode Create(int value, string? label = null, [CallerLineNumber] int line = 0)
    {
        var node = new TracedNode(_t, _id, _count++, value);
        _t.Emit("nodes.add", line, ("id", _id), ("node", node.Id), ("value", value), ("label", label));
        return node;
    }

    /// <summary>Allocate a node that holds several keys in order, as a B-tree node does.</summary>
    public TracedNode CreateKeys(IEnumerable<int> keys, [CallerLineNumber] int line = 0)
    {
        var node = new TracedNode(_t, _id, _count++, 0) { KeyList = [.. keys] };
        _t.Emit("nodes.add", line, ("id", _id), ("node", node.Id), ("keys", node.KeyList.ToArray()));
        return node;
    }

    /// <summary>Release a node that nothing links to any more.</summary>
    public void Free(TracedNode node, [CallerLineNumber] int line = 0) =>
        _t.Emit("nodes.free", line, ("id", _id), ("node", node.Id));

    /// <summary>Show a named reference to a node. Null shows it pointing at nothing.</summary>
    public void Pointer(string name, TracedNode? node, [CallerLineNumber] int line = 0) =>
        _t.Emit("nodes.pointer", line, ("id", _id), ("name", name), ("node", node?.Id));

    /// <summary>Stop showing a named reference.</summary>
    public void Drop(string name, [CallerLineNumber] int line = 0) =>
        _t.Emit("nodes.drop", line, ("id", _id), ("name", name));
}

/// <summary>A growing list of integers, for showing output such as a visiting order.</summary>
public sealed class TracedList
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly List<int> _items = [];

    internal TracedList(Tracer t, string id, string? of, int line)
    {
        (_t, _id) = (t, id);
        _t.Emit("seq.new", line, ("id", id), ("kind", "list"), ("of", of));
    }

    public int Count => _items.Count;

    public bool IsEmpty => _items.Count == 0;

    public int Get(int i) => _items[i];

    public int[] ToArray() => _items.ToArray();

    public void Append(int value, [CallerLineNumber] int line = 0)
    {
        _items.Add(value);
        _t.Emit("seq.push_back", line, ("id", _id), ("value", value));
    }
}

/// <summary>
/// A queue that always pops the value with the smallest priority.
/// Ties go to the smaller value, then to the earlier push, in every language.
/// </summary>
public sealed class TracedPriorityQueue
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly List<(double Priority, int Value)> _items = [];

    internal TracedPriorityQueue(Tracer t, string id, string? of, int line)
    {
        (_t, _id) = (t, id);
        _t.Emit("seq.new", line, ("id", id), ("kind", "priority"), ("of", of));
    }

    public int Count => _items.Count;

    public bool IsEmpty => _items.Count == 0;

    public double MinPriority => _items[0].Priority;

    public void Push(int value, double priority, [CallerLineNumber] int line = 0)
    {
        int i = 0;
        while (i < _items.Count && _items[i].CompareTo((priority, value)) <= 0) i++;
        _items.Insert(i, (priority, value));
        _t.Emit("seq.insert", line, ("id", _id), ("i", i), ("value", value), ("priority", priority));
    }

    public int Pop([CallerLineNumber] int line = 0)
    {
        int value = _items[0].Value;
        _items.RemoveAt(0);
        _t.Emit("seq.pop_front", line, ("id", _id));
        return value;
    }
}

/// <summary>A last-in, first-out stack of integers.</summary>
/// <summary>A last-in, first-out stack of short strings, such as operators or brackets.</summary>
public sealed class TracedSymbolStack
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly Stack<string> _items = new();

    internal TracedSymbolStack(Tracer t, string id, int line)
    {
        (_t, _id) = (t, id);
        _t.Emit("seq.new", line, ("id", id), ("kind", "stack"), ("of", null));
    }

    public int Count => _items.Count;

    public bool IsEmpty => _items.Count == 0;

    public string Top => _items.Peek();

    public void Push(string value, [CallerLineNumber] int line = 0)
    {
        _items.Push(value);
        _t.Emit("seq.push_back", line, ("id", _id), ("value", value));
    }

    public string Pop([CallerLineNumber] int line = 0)
    {
        string value = _items.Pop();
        _t.Emit("seq.pop_back", line, ("id", _id));
        return value;
    }
}

public sealed class TracedStack
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly Stack<int> _items = new();

    internal TracedStack(Tracer t, string id, string? of, int line)
    {
        (_t, _id) = (t, id);
        _t.Emit("seq.new", line, ("id", id), ("kind", "stack"), ("of", of));
    }

    public int Count => _items.Count;

    public bool IsEmpty => _items.Count == 0;

    public int Top => _items.Peek();

    public void Push(int value, [CallerLineNumber] int line = 0)
    {
        _items.Push(value);
        _t.Emit("seq.push_back", line, ("id", _id), ("value", value));
    }

    public int Pop([CallerLineNumber] int line = 0)
    {
        int value = _items.Pop();
        _t.Emit("seq.pop_back", line, ("id", _id));
        return value;
    }
}

/// <summary>A first-in, first-out queue of short strings, such as process names.</summary>
public sealed class TracedSymbolQueue
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly Queue<string> _items = new();

    internal TracedSymbolQueue(Tracer t, string id, int line)
    {
        (_t, _id) = (t, id);
        _t.Emit("seq.new", line, ("id", id), ("kind", "queue"), ("of", null));
    }

    public int Count => _items.Count;

    public bool IsEmpty => _items.Count == 0;

    public string Front => _items.Peek();

    public void Push(string value, [CallerLineNumber] int line = 0)
    {
        _items.Enqueue(value);
        _t.Emit("seq.push_back", line, ("id", _id), ("value", value));
    }

    public string Pop([CallerLineNumber] int line = 0)
    {
        string value = _items.Dequeue();
        _t.Emit("seq.pop_front", line, ("id", _id));
        return value;
    }
}

/// <summary>A growing list of short strings.</summary>
public sealed class TracedSymbolList
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly List<string> _items = [];

    internal TracedSymbolList(Tracer t, string id, int line)
    {
        (_t, _id) = (t, id);
        _t.Emit("seq.new", line, ("id", id), ("kind", "list"), ("of", null));
    }

    public int Count => _items.Count;

    public bool IsEmpty => _items.Count == 0;

    public string Get(int i) => _items[i];

    public string[] ToArray() => _items.ToArray();

    public void Append(string value, [CallerLineNumber] int line = 0)
    {
        _items.Add(value);
        _t.Emit("seq.push_back", line, ("id", _id), ("value", value));
    }
}

/// <summary>
/// A priority queue of short strings. Ties go to the string that comes first by character code
/// (ordinal order), then to the earlier push, in every language.
/// </summary>
public sealed class TracedSymbolPriorityQueue
{
    private readonly Tracer _t;
    private readonly string _id;
    private readonly List<(double Priority, string Value)> _items = [];

    internal TracedSymbolPriorityQueue(Tracer t, string id, int line)
    {
        (_t, _id) = (t, id);
        _t.Emit("seq.new", line, ("id", id), ("kind", "priority"), ("of", null));
    }

    public int Count => _items.Count;

    public bool IsEmpty => _items.Count == 0;

    public double MinPriority => _items[0].Priority;

    public void Push(string value, double priority, [CallerLineNumber] int line = 0)
    {
        int i = 0;
        while (i < _items.Count && (_items[i].Priority < priority
            || (_items[i].Priority == priority && string.CompareOrdinal(_items[i].Value, value) <= 0))) i++;
        _items.Insert(i, (priority, value));
        _t.Emit("seq.insert", line, ("id", _id), ("i", i), ("value", value), ("priority", priority));
    }

    public string Pop([CallerLineNumber] int line = 0)
    {
        string value = _items[0].Value;
        _items.RemoveAt(0);
        _t.Emit("seq.pop_front", line, ("id", _id));
        return value;
    }
}
