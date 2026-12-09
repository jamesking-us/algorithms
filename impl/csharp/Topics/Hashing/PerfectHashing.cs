// Perfect hashing (FKS): a static set of n keys in O(n) space with lookups that read two
// places. A first hash splits the keys into n buckets; a bucket of b keys gets its own table of
// b^2 slots and its own hash, drawn at random until no two of its keys collide.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>A set of distinct keys below 101, fixed when it is built.</summary>
public sealed class PerfectHashing
{
    /// <summary>Keys must be smaller than this.</summary>
    public const int Prime = 101;
    private static readonly string[] Columns = ["keys", "slots", "a", "b", "tries"];

    private readonly Tracer _t;
    private readonly Prng _prng;
    private readonly TracedBuckets _first;
    private readonly int _a;
    private readonly int _b;
    private readonly TracedGrid _params;
    private readonly List<int> _starts = []; // where each bucket's table begins in the second level
    private readonly List<int> _sizes = [];
    private readonly TracedBuckets _second;

    public PerfectHashing(Tracer t, IReadOnlyList<int> keys, ulong seed)
    {
        _t = t;
        _prng = new Prng(seed);
        int n = keys.Count;
        _first = t.Buckets("first level", n);
        (_a, _b) = FirstLevel(keys);
        _params = t.Table("second-level hashes", Enumerable.Range(0, n).Select(j => j.ToString()).ToList(), Columns);
        var labels = new List<string>();
        for (int j = 0; j < n; j++)
        {
            int size = _first.Size(j) * _first.Size(j);
            _starts.Add(labels.Count);
            _sizes.Add(size);
            for (int s = 0; s < size; s++)
            {
                labels.Add($"{j}.{s}");
            }
        }
        _second = t.Buckets("second level", labels.Count, labels);
        for (int j = 0; j < n; j++)
        {
            SecondLevel(j);
        }
    }

    /// <summary>A member of the universal family: ((a * key + b) mod 101) mod size.</summary>
    public static int Universal(int a, int b, int key, int size) => (a * key + b) % Prime % size;

    /// <summary>A random member of the universal family: 1 &lt;= a &lt; 101, 0 &lt;= b &lt; 101.</summary>
    private (int A, int B) Draw()
    {
        int a = 1 + _prng.NextInt(Prime - 1);
        int b = _prng.NextInt(Prime);
        return (a, b);
    }

    /// <summary>Hash every key into one of n chains, again until the squares of their lengths sum to at most 4n.</summary>
    private (int A, int B) FirstLevel(IReadOnlyList<int> keys)
    {
        int n = keys.Count;
        while (true)
        {
            var (a, b) = Draw();
            _t.Set("h", $"(({a}*x + {b}) mod {Prime}) mod {n}");
            foreach (int key in keys)
            {
                _first.Put(Universal(a, b, key, n), key);
            }
            int space = 0;
            for (int j = 0; j < n; j++)
            {
                space += _first.Size(j) * _first.Size(j);
            }
            _t.Set("second-level slots", $"sum of squares = {space}, at most {4 * n}");
            if (space <= 4 * n)
            {
                return (a, b);
            }
            _t.Note($"The buckets are too uneven: {space} slots would be more than {4 * n}. Draw another first hash");
            _first.Resize(n);
        }
    }

    /// <summary>Give bucket j a table of b^2 slots and draw hashes until its keys land in different slots.</summary>
    private void SecondLevel(int j)
    {
        int count = _first.Size(j);
        _params.Set(j, 0, count);
        _params.Set(j, 1, _sizes[j]);
        if (count == 0)
        {
            return;
        }
        int tries = 0;
        while (true)
        {
            tries++;
            var (a, b) = Draw();
            _params.Set(j, 2, a);
            _params.Set(j, 3, b);
            _params.Set(j, 4, tries);
            _t.Set("h", $"(({a}*x + {b}) mod {Prime}) mod {_sizes[j]}");
            var placed = new List<int>();
            for (int i = 0; i < count; i++)
            {
                int key = _first.Key(j, i);
                int slot = _starts[j] + Universal(a, b, key, _sizes[j]);
                _second.Probe(slot);
                if (_second.Size(slot) == 1)
                {
                    _t.Note($"{key} collides with {_second.PeekKey(slot, 0)} in slot {j}.{slot - _starts[j]}: empty this table and draw again");
                    foreach (int taken in placed)
                    {
                        _second.Remove(taken, 0);
                    }
                    break;
                }
                _second.Put(slot, key);
                placed.Add(slot);
            }
            if (placed.Count == count)
            {
                return;
            }
        }
    }

    /// <summary>Two reads: the key's row of parameters, then one slot of the second level.</summary>
    public bool Contains(int key)
    {
        int n = _first.Count;
        int j = Universal(_a, _b, key, n);
        _t.Set("h", $"(({_a}*{key} + {_b}) mod {Prime}) mod {n} = {j}");
        if (_sizes[j] == 0)
        {
            _params.Get(j, 1);
            _t.Note($"Bucket {j} has no keys, so {key} is not in the set");
            return false;
        }
        int a = _params.Get(j, 2);
        int b = _params.Get(j, 3);
        int slot = Universal(a, b, key, _sizes[j]);
        _t.Set("h", $"(({a}*{key} + {b}) mod {Prime}) mod {_sizes[j]} = {slot}");
        int at = _starts[j] + slot;
        _second.Probe(at);
        if (_second.Size(at) == 1 && _second.Key(at, 0) == key)
        {
            return true;
        }
        _t.Note($"{key} is not in the set: slot {j}.{slot} is the only place it could be");
        return false;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<int> keys = input.GetProperty("keys").EnumerateArray().Select(key => key.GetInt32()).ToList();
        var set = new PerfectHashing(t, keys, input.GetProperty("seed").GetUInt64());
        foreach (JsonElement key in input.GetProperty("lookups").EnumerateArray())
        {
            set.Contains(key.GetInt32());
        }
    }
}
