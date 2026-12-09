// Consistent hashing: servers and keys are hashed onto the same ring, and a key belongs to
// the first server at or after it. When a server joins or leaves, only the keys next to it move.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// Servers on a ring, each at <c>replicas</c> points, and the keys each one holds.
/// <c>_points</c> holds the ring positions of the server points in increasing order, and
/// <c>_owner[i]</c> is the number of the server whose point is at <c>_points[i]</c>.
/// </summary>
public sealed class HashRing
{
    /// <summary>Positions on the ring, numbered clockwise from the top.</summary>
    public const int Ring = 64;

    private const double Radius = 0.8; // of the ring as it is drawn

    private readonly Tracer _t;
    private readonly IReadOnlyList<string> _names; // every server that may ever join: its number is its place in this list
    private readonly int _replicas;
    private readonly TracedPlane _circle;
    private readonly TracedArray _points;
    private readonly TracedGrid _load;
    private int _size; // server points on the ring
    private readonly List<int> _owner = [];
    private readonly List<int> _dot = []; // _dot[i] is the mark on the circle for _points[i]
    private readonly bool[] _taken = new bool[Ring]; // ring positions that hold a server point
    private readonly bool[] _joined;
    private readonly List<string> _keys = []; // every key stored, in order of arrival
    private readonly List<int> _keyPosition = [];
    private readonly List<int> _keyDot = [];
    private readonly List<int>[] _held; // _held[s]: the keys server s holds, as numbers into _keys

    public HashRing(Tracer t, IReadOnlyList<string> names, int replicas)
    {
        _t = t;
        _names = names;
        _replicas = replicas;
        _circle = t.Plane("circle", JsonDocument.Parse("""{"x_min": -1, "x_max": 1, "y_min": -1, "y_max": 1}""").RootElement);
        _points = t.Array("points", new int[replicas * names.Count]);
        _load = t.Table("load", ["keys"], names);
        _circle.Path("ring", Enumerable.Range(0, Ring).Select(At), closed: true);
        _points.Extent(0, _points.Length);
        _joined = new bool[names.Count];
        _held = new List<int>[names.Count];
        for (int server = 0; server < names.Count; server++)
        {
            _held[server] = [];
        }
    }

    /// <summary>The number of servers on the ring.</summary>
    public int Servers { get; private set; }

    /// <summary>The number of keys stored.</summary>
    public int KeyCount => _keys.Count;

    /// <summary>
    /// A 32-bit number computed from every letter of the name, then scrambled.
    /// Without the scrambling, names that differ in one letter would land side by side.
    /// </summary>
    public static uint HashOf(string name)
    {
        uint h = 0;
        foreach (char letter in name)
        {
            h = h * 37 + letter; // unsigned arithmetic keeps 32 bits
        }
        h ^= h >> 16;
        h *= 0x85EBCA6B;
        h ^= h >> 13;
        h *= 0xC2B2AE35;
        h ^= h >> 16;
        return h;
    }

    /// <summary>Where a name falls on the ring.</summary>
    public static int PositionOf(string name) => (int)(HashOf(name) % Ring);

    /// <summary>Whether a ring position lies after <c>before</c> and at or before <c>upto</c>, going clockwise.</summary>
    public static bool InArc(int position, int before, int upto)
    {
        if (before < upto)
        {
            return before < position && position <= upto;
        }
        return position > before || position <= upto; // the arc passes the top of the ring
    }

    /// <summary>The place on the circle of a ring position: 0 at the top, going clockwise.</summary>
    private static (double X, double Y) At(int position)
    {
        double angle = 2.0 * Fmath.Pi * position / Ring;
        return (Radius * Fmath.Sin(angle), Radius * Fmath.Cos(angle));
    }

    /// <summary>Binary search for the first server point at or after a position, wrapping round to the first of all.</summary>
    private int Successor(int position)
    {
        int lo = 0;
        int hi = _size;
        while (lo < hi)
        {
            int mid = (lo + hi) / 2;
            if (_points.Get(mid) < position)
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
        if (lo == _size)
        {
            lo = 0; // past the last point: carry on round to the first
        }
        _points.Pointer("found", lo);
        return lo;
    }

    /// <summary>The number of the server a key belongs to. There must be a server on the ring.</summary>
    public int Locate(string key)
    {
        int position = PositionOf(key);
        _t.Set("hash", $"{key} -> {position}");
        return _owner[Successor(position)];
    }

    /// <summary>Store a key on the server it belongs to, and return that server's number.</summary>
    public int Put(string key)
    {
        if (_keys.Contains(key))
        {
            return Locate(key); // stored already: it is where a lookup finds it
        }
        int position = PositionOf(key);
        _t.Set("hash", $"{key} -> {position}");
        (double x, double y) = At(position);
        int dot = _circle.Add(x, y, key);
        int i = Successor(position);
        int server = _owner[i];
        _circle.Pair(dot, _dot[i]);
        _circle.Group(dot, server);
        _keys.Add(key);
        _keyPosition.Add(position);
        _keyDot.Add(dot);
        _held[server].Add(_keys.Count - 1);
        _load.Set(0, server, _held[server].Count);
        return server;
    }

    /// <summary>Find the server a key belongs to, as a client would.</summary>
    public int Lookup(string key)
    {
        int server = Locate(key);
        _t.Note($"{key} is at {PositionOf(key)}: the first server point at or after it belongs to {_names[server]}");
        return server;
    }

    /// <summary>Put a server on the ring. Returns how many keys moved to it.</summary>
    public int Join(int server)
    {
        if (_joined[server])
        {
            return 0;
        }
        _joined[server] = true;
        Servers++;
        _load.Set(0, server, 0);
        int moved = 0;
        for (int replica = 1; replica <= _replicas; replica++)
        {
            string point = $"{_names[server]}_{replica}";
            int position = PositionOf(point);
            while (_taken[position])
            {
                position = (position + 1) % Ring; // that position has a server point already: take the next
            }
            _taken[position] = true;
            _t.Set("hash", $"{point} -> {position}");
            int i = Insert(position, server);
            moved += TakeOver(i);
        }
        return moved;
    }

    /// <summary>Add a server point, keeping the points in order. Returns where it went.</summary>
    private int Insert(int position, int server)
    {
        int i = _size;
        while (i > 0 && _points.Peek(i - 1) > position)
        {
            _points.Set(i, _points.Peek(i - 1)); // shift the later points up to make room
            i--;
        }
        _points.Set(i, position);
        _size++;
        (double x, double y) = At(position);
        int dot = _circle.Add(x, y, _names[server], "diamond");
        _circle.Group(dot, server);
        _owner.Insert(i, server);
        _dot.Insert(i, dot);
        return i;
    }

    /// <summary>Move to the new point at <c>_points[i]</c> the keys between the point before it and itself.</summary>
    private int TakeOver(int i)
    {
        if (_size == 1)
        {
            return 0;
        }
        int server = _owner[i];
        int after = _owner[(i + 1) % _size]; // until now these keys went on to the next point
        if (after == server)
        {
            return 0;
        }
        int before = _points.Peek((i + _size - 1) % _size);
        int position = _points.Peek(i);
        List<int> moving = _held[after].Where(k => InArc(_keyPosition[k], before, position)).ToList();
        if (moving.Count == 0)
        {
            return 0;
        }
        _circle.Path("arc", Arc(before, position), state: "active");
        string listed = string.Join(", ", moving.Select(k => _keys[k]));
        _t.Note($"{_names[server]} takes the keys after {before} up to {position} from {_names[after]}: {listed}");
        foreach (int k in moving)
        {
            _circle.Group(_keyDot[k], server);
            _held[server].Add(k);
        }
        _held[after].RemoveAll(moving.Contains);
        _load.Set(0, after, _held[after].Count);
        _load.Set(0, server, _held[server].Count);
        _circle.Path("arc", []);
        return moving.Count;
    }

    /// <summary>The stretch of the ring from one position clockwise to another.</summary>
    private static List<(double X, double Y)> Arc(int before, int position)
    {
        List<(double X, double Y)> arc = [At(before)];
        while (before != position)
        {
            before = (before + 1) % Ring;
            arc.Add(At(before));
        }
        return arc;
    }

    /// <summary>Take a server off the ring. Its keys go to whichever server now follows them. Returns how many.</summary>
    public int Leave(int server)
    {
        if (!_joined[server] || Servers == 1)
        {
            return 0;
        }
        _joined[server] = false;
        Servers--;
        int i = 0;
        while (i < _size)
        {
            if (_owner[i] == server)
            {
                Remove(i);
            }
            else
            {
                i++;
            }
        }
        List<int> orphans = _held[server];
        _held[server] = [];
        _load.Set(0, server, 0);
        if (orphans.Count > 0)
        {
            _t.Note($"{_names[server]} has left: each of its keys goes on round the ring to the next server point");
        }
        foreach (int k in orphans)
        {
            i = Successor(_keyPosition[k]);
            int heir = _owner[i];
            _circle.Pair(_keyDot[k], _dot[i]);
            _circle.Group(_keyDot[k], heir);
            _held[heir].Add(k);
            _load.Set(0, heir, _held[heir].Count);
        }
        return orphans.Count;
    }

    /// <summary>Take the server point at <c>_points[i]</c> off the ring and close the gap.</summary>
    private void Remove(int i)
    {
        _taken[_points.Peek(i)] = false;
        _circle.Remove(_dot[i]);
        for (int j = i; j < _size - 1; j++)
        {
            _points.Set(j, _points.Peek(j + 1));
        }
        _size--;
        _points.Extent(_size, _points.Length);
        _owner.RemoveAt(i);
        _dot.RemoveAt(i);
    }

    /// <summary>How many of the keys would change server under "hash mod servers" when the number of servers changes.</summary>
    public int MovedByModulo(int before, int after) =>
        _keys.Count(key => HashOf(key) % (uint)before != HashOf(key) % (uint)after);
}

public static class ConsistentHashing
{
    public static void Run(JsonElement input, Tracer t)
    {
        List<string> names = input.GetProperty("servers").EnumerateArray().Select(name => name.GetString()!).ToList();
        var ring = new HashRing(t, names, input.GetProperty("replicas").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            string what = operation[1].GetString()!;
            if (name == "join")
            {
                int servers = ring.Servers;
                int moved = ring.Join(names.IndexOf(what));
                if (servers > 0 && ring.Servers > servers && ring.KeyCount > 0)
                {
                    int modulo = ring.MovedByModulo(servers, servers + 1);
                    t.Note($"{moved} of {ring.KeyCount} keys moved to {what}. Under hash mod servers, going from {servers} to {servers + 1} would move {modulo} of them");
                }
            }
            else if (name == "leave")
            {
                int servers = ring.Servers;
                int moved = ring.Leave(names.IndexOf(what));
                if (ring.Servers < servers && ring.KeyCount > 0)
                {
                    int modulo = ring.MovedByModulo(servers, servers - 1);
                    t.Note($"{moved} of {ring.KeyCount} keys moved off {what}. Under hash mod servers, going from {servers} to {servers - 1} would move {modulo} of them");
                }
            }
            else if (name == "put" && ring.Servers > 0)
            {
                ring.Put(what);
            }
            else if (name == "lookup" && ring.Servers > 0)
            {
                ring.Lookup(what);
            }
        }
    }
}
