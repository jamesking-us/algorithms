// Learned index: a model of "where in the sorted array is this key?" in place of a search tree.
//
// Fit a straight line of position against key by least squares and record the largest error it makes on
// the stored keys. A lookup predicts a position and binary-searches only the window of that many slots
// either side. The two-stage version uses the first line to choose one of a few second-stage lines, each
// fitted to its own stretch of keys and each with its own, smaller, error bound.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public sealed class LearnedIndex
{
    private const int KeysColumn = 0, ErrorColumn = 1; // columns of the models table

    /// <summary>position = slope * key + intercept, fitted to Count keys, and wrong by at most Error slots on them.</summary>
    public sealed class Line(double slope, double intercept, int count)
    {
        public double Slope { get; } = slope;
        public double Intercept { get; } = intercept;
        public int Count { get; } = count;
        public int Error { get; set; }
    }

    /// <summary>The slot the line predicts for a key, rounded and kept inside an array of size slots.</summary>
    public static int Predict(Line line, int key, int size)
    {
        double p = line.Slope * key + line.Intercept;
        if (p <= 0.0)
        {
            return 0;
        }
        if (p >= size - 1)
        {
            return size - 1;
        }
        return (int)(p + 0.5);
    }

    /// <summary>The least-squares line through the points (keys[i], i) for the count slots from first on.</summary>
    public static Line Fit(IReadOnlyList<int> keys, int first, int count, int size)
    {
        if (count == 0)
        {
            return new Line(0.0, 0.0, 0);
        }
        double meanKey = 0.0;
        double meanSlot = 0.0;
        for (int i = first; i < first + count; i++)
        {
            meanKey += keys[i];
            meanSlot += i;
        }
        meanKey /= count;
        meanSlot /= count;
        double spread = 0.0; // the sum of (key - mean)^2
        double together = 0.0; // the sum of (key - mean) * (slot - mean)
        for (int i = first; i < first + count; i++)
        {
            spread += (keys[i] - meanKey) * (keys[i] - meanKey);
            together += (keys[i] - meanKey) * (i - meanSlot);
        }
        double slope = spread > 0.0 ? together / spread : 0.0;
        var line = new Line(slope, meanSlot - slope * meanKey, count);
        for (int i = first; i < first + count; i++)
        {
            int miss = Math.Abs(i - Predict(line, keys[i], size));
            if (miss > line.Error)
            {
                line.Error = miss;
            }
        }
        return line;
    }

    private readonly Tracer _t;
    private readonly TracedPlane _plane;
    private readonly int _stages;
    private readonly int _leaves;
    private int _size;
    private readonly TracedArray _keys;
    private readonly TracedGrid _models;
    private readonly List<int> _points = [];
    private Line _root = new(0.0, 0.0, 0);
    private List<Line> _leafLines = [];
    private int _trainedSize;
    private int _slack; // how many of the inserts since training the error bounds have been widened for
    private readonly int[] _probes = [0, 0, 0]; // by binary search, by the one line, by the two stages
    private List<int> _marked = []; // slots marked as found or missed

    /// <summary>Inserts since the models were fitted.</summary>
    public int Stale { get; private set; }

    public LearnedIndex(IReadOnlyList<int> keys, int capacity, int stages, int leaves, TracedPlane plane, Tracer t)
    {
        _t = t;
        _plane = plane;
        _stages = stages;
        _leaves = leaves;
        _size = keys.Count;
        _keys = t.Array("keys", keys.Concat(Enumerable.Repeat(0, capacity - keys.Count)));
        if (capacity > keys.Count)
        {
            _keys.Extent(keys.Count, capacity);
        }
        List<string> rows = ["line"];
        if (stages == 2)
        {
            rows = ["one line"];
            for (int leaf = 0; leaf < leaves; leaf++)
            {
                rows.Add($"leaf {leaf}");
            }
        }
        _models = t.Table("models", rows, ["keys", "max error"]);
        for (int i = 0; i < keys.Count; i++)
        {
            _points.Add(plane.Add(keys[i], i));
        }
        Train();
    }

    private List<int> Stored() => Enumerable.Range(0, _size).Select(i => _keys.Peek(i)).ToList();

    /// <summary>The line between two keys, moved up by shift slots, for drawing.</summary>
    private static List<(double X, double Y)> Segment(Line line, int low, int high, int shift) =>
        [(low, line.Slope * low + line.Intercept + shift), (high, line.Slope * high + line.Intercept + shift)];

    private void ShowRoot()
    {
        List<int> keys = Stored();
        int bound = _root.Error + _slack;
        _models.Set(0, KeysColumn, _root.Count);
        _models.Set(0, ErrorColumn, bound);
        _plane.Path("line", Segment(_root, keys[0], keys[^1], 0), state: "active");
        _plane.Path("upper bound", Segment(_root, keys[0], keys[^1], bound), state: "frontier");
        _plane.Path("lower bound", Segment(_root, keys[0], keys[^1], -bound), state: "frontier");
    }

    /// <summary>Fit the line to the keys as they are now and, with two stages, a line for each leaf.</summary>
    public void Train()
    {
        List<int> keys = Stored();
        _trainedSize = _size;
        Stale = 0;
        _slack = 0;
        _root = Fit(keys, 0, _size, _size);
        ShowRoot();
        _leafLines = [];
        if (_stages == 2)
        {
            // The first line is never steeper downhill than flat, so the keys of one leaf are next to each other.
            int start = 0;
            for (int leaf = 0; leaf < _leaves; leaf++)
            {
                int end = start;
                while (end < _size && LeafOf(keys[end]) == leaf)
                {
                    end++;
                }
                Line line = Fit(keys, start, end - start, _size);
                _leafLines.Add(line);
                _models.Set(1 + leaf, KeysColumn, line.Count);
                _models.Set(1 + leaf, ErrorColumn, line.Error);
                for (int i = start; i < end; i++)
                {
                    _plane.Group(_points[i], leaf);
                }
                if (end > start)
                {
                    _plane.Path($"leaf {leaf}", Segment(line, keys[start], keys[end - 1], 0), state: "path");
                }
                else
                {
                    _plane.Path($"leaf {leaf}", []);
                }
                start = end;
            }
        }
    }

    /// <summary>The second-stage line the first line sends a key to.</summary>
    private int LeafOf(int key) => Predict(_root, key, _trainedSize) * _leaves / _trainedSize;

    /// <summary>Binary search for the key in slots lo..hi. Returns its slot, or -1, and the number of keys looked at.</summary>
    private (int Found, int Probes) Search(string name, int key, int lo, int hi)
    {
        int probes = 0;
        int found = -1;
        _keys.Range(name, lo, hi);
        while (lo <= hi && found < 0)
        {
            int mid = (lo + hi) / 2;
            probes++;
            int value = _keys.Get(mid);
            if (value == key)
            {
                found = mid;
            }
            else if (value < key)
            {
                lo = mid + 1;
                _keys.Range(name, lo, hi);
            }
            else
            {
                hi = mid - 1;
                _keys.Range(name, lo, hi);
            }
        }
        _keys.Range(name, 0, -1);
        return (found, probes);
    }

    /// <summary>Predict a slot for the key and search only within bound slots of it.</summary>
    private (int Found, int Probes) Window(string name, int key, Line line, int bound)
    {
        int guess = Predict(line, key, _size);
        _keys.Pointer("predicted", guess);
        int lo = guess - bound > 0 ? guess - bound : 0;
        int hi = guess + bound < _size - 1 ? guess + bound : _size - 1;
        (int Found, int Probes) result = Search(name, key, lo, hi);
        _keys.Pointer("predicted", -1);
        return result;
    }

    /// <summary>Look the key up by binary search, by the one line and, with two stages, by a leaf's line.
    /// Returns the slot each of them found, -1 for none.</summary>
    public List<int> Lookup(int key)
    {
        _t.Set("looking for", key);
        (int found, int probes) = Search("binary search", key, 0, _size - 1);
        List<int> answers = [found];
        _probes[0] += probes;
        _t.Set("probes: binary search", _probes[0]);
        (found, probes) = Window("one line", key, _root, _root.Error + _slack);
        answers.Add(found);
        _probes[1] += probes;
        _t.Set("probes: one line", _probes[1]);
        if (_stages == 2)
        {
            Line line = _leafLines[LeafOf(key)];
            if (line.Count == 0)
            {
                (found, probes) = (-1, 0); // no stored key is sent to this leaf, so this one is not stored
            }
            else
            {
                (found, probes) = Window("two stages", key, line, line.Error);
            }
            answers.Add(found);
            _probes[2] += probes;
            _t.Set("probes: two stages", _probes[2]);
        }
        if (answers[^1] >= 0)
        {
            _keys.Mark(answers[^1], "done");
            _marked.Add(answers[^1]);
        }
        else if (answers[0] >= 0)
        {
            _keys.Mark(answers[0], "target");
            _marked.Add(answers[0]);
            _t.Note($"{key} is stored in slot {answers[0]}, but the model looked only where its old error bound "
                + "allowed: the key is missed");
        }
        return answers;
    }

    /// <summary>Put a new key in its sorted place. Every later key moves up one slot, and the models know nothing
    /// of it.</summary>
    public void Insert(int key)
    {
        foreach (int i in _marked)
        {
            _keys.Mark(i, "idle"); // the marks would stay behind while the keys move on
        }
        _marked = [];
        int at = 0;
        while (at < _size && _keys.Peek(at) < key)
        {
            at++;
        }
        for (int i = _size; i > at; i--)
        {
            _keys.Set(i, _keys.Peek(i - 1));
        }
        _keys.Set(at, key);
        _size++;
        for (int i = at; i < _points.Count; i++)
        {
            _plane.Move(_points[i], _plane.X(_points[i]), i + 1);
        }
        _points.Insert(at, _plane.Add(key, at));
        Stale++;
        if (_stages == 2)
        {
            _t.Note("A leaf's bound says nothing about a new key at its edge, so the two-stage model is fitted again");
            Train();
        }
    }

    /// <summary>Allow for the inserts since training: each moved a stored key by at most one slot.</summary>
    public void Widen()
    {
        _slack = Stale;
        ShowRoot();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Fitted line");
        t.Legend("frontier", "Error bound");
        t.Legend("path", "Second-stage line");
        t.Legend("done", "Found");
        t.Legend("target", "Stored, but missed");
        List<JsonElement> operations = input.GetProperty("operations").EnumerateArray().ToList();
        int inserts = operations.Count(operation => operation[0].GetString() == "insert");
        TracedPlane plane = t.Plane("positions", input.GetProperty("plane"));
        List<int> keys = input.GetProperty("keys").EnumerateArray().Select(v => v.GetInt32()).ToList();
        var index = new LearnedIndex(keys, keys.Count + inserts, input.GetProperty("stages").GetInt32(),
            input.GetProperty("leaves").GetInt32(), plane, t);
        foreach (JsonElement operation in operations)
        {
            switch (operation[0].GetString())
            {
                case "lookup":
                    index.Lookup(operation[1].GetInt32());
                    break;
                case "insert":
                    t.Note($"Insert {operation[1].GetInt32()}: the keys after it each move up one slot");
                    index.Insert(operation[1].GetInt32());
                    break;
                case "widen":
                    t.Note($"Widen the error bound by {index.Stale}, the number of inserts since the line was fitted");
                    index.Widen();
                    break;
                case "retrain":
                    t.Note("Fit the model again to the keys as they are now");
                    index.Train();
                    break;
            }
        }
    }
}
