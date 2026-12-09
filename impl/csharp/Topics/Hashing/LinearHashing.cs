// Linear hashing: a hash table that grows one bucket at a time. Each overflow splits the
// bucket at the split pointer, which sweeps the table in order, whichever bucket overflowed.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// A set of non-negative integers in buckets of <c>capacity</c> keys, plus overflow chains.
/// The table starts with <c>initial</c> buckets and may grow to <c>room</c>. In round <c>level</c> the
/// hash is key mod (initial * 2^level); buckets before the split pointer have already been
/// split this round, and their keys are placed by the next round's hash instead.
/// </summary>
public sealed class LinearHashTable
{
    private readonly Tracer _t;
    private readonly int _initial;
    private readonly int _capacity;
    private int _level;
    private int _split; // the next bucket to split
    private readonly TracedBuckets _table;

    public LinearHashTable(Tracer t, int initial, int capacity, int room)
    {
        _t = t;
        _initial = initial;
        _capacity = capacity;
        _table = t.Buckets("table", room);
        t.Legend("pivot", "Next to split");
        _table.Mark(0, "pivot");
        Show();
    }

    /// <summary>The number of buckets in use.</summary>
    public int Buckets => (_initial << _level) + _split;

    private void Show()
    {
        _t.Set("level", _level);
        _t.Set("split pointer", _split);
        _t.Set("buckets in use", Buckets);
    }

    /// <summary>The key's bucket: by this round's hash, or the next round's if that bucket is already split.</summary>
    public int Address(int key)
    {
        int size = _initial << _level;
        int bucket = key % size;
        if (bucket < _split)
        {
            bucket = key % (2 * size);
            _t.Set("hash", $"{key} mod {size} = {key % size}, already split: {key} mod {2 * size} = {bucket}");
        }
        else
        {
            _t.Set("hash", $"{key} mod {size} = {bucket}");
        }
        return bucket;
    }

    private bool Find(int bucket, int key)
    {
        _table.Probe(bucket);
        for (int i = 0; i < _table.Size(bucket); i++)
        {
            if (_table.Key(bucket, i) == key)
            {
                return true;
            }
        }
        return false;
    }

    public bool Contains(int key) => Find(Address(key), key);

    /// <summary>Add a key. Returns false if it was already there. An overflow triggers one split.</summary>
    public bool Add(int key)
    {
        int bucket = Address(key);
        if (Find(bucket, key))
        {
            return false;
        }
        bool overflow = _table.Size(bucket) >= _capacity;
        _table.Put(bucket, key);
        if (overflow)
        {
            _t.Note($"Bucket {bucket} holds more than {_capacity} keys: {key} goes on its overflow chain");
            SplitNext();
        }
        return true;
    }

    /// <summary>Split the bucket at the split pointer into itself and one new bucket at the end.</summary>
    private void SplitNext()
    {
        int size = _initial << _level;
        if (size + _split == _table.Count)
        {
            _t.Note("There is no room for another bucket, so the table does not grow");
            return;
        }
        int old = _split;
        int fresh = old + size;
        _t.Note($"Split bucket {old}, the one at the split pointer: its keys are rehashed mod {2 * size}, into {old} or {fresh}");
        _table.Probe(old);
        int i = 0;
        while (i < _table.Size(old))
        {
            int key = _table.Key(old, i);
            if (key % (2 * size) == fresh)
            {
                _table.Remove(old, i);
                _table.Put(fresh, key);
            }
            else
            {
                i++;
            }
        }
        _table.Mark(old, "idle");
        _split++;
        if (_split == size)
        {
            _level++;
            _split = 0;
            _t.Note($"Every bucket of the round is split: the table has {2 * size} buckets and the pointer goes back to 0");
        }
        _table.Mark(_split, "pivot");
        Show();
    }
}

public static class LinearHashing
{
    public static void Run(JsonElement input, Tracer t)
    {
        var table = new LinearHashTable(t, input.GetProperty("buckets").GetInt32(), input.GetProperty("capacity").GetInt32(),
            input.GetProperty("room").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            int key = operation[1].GetInt32();
            switch (operation[0].GetString())
            {
                case "add":
                    table.Add(key);
                    break;
                case "contains":
                    table.Contains(key);
                    break;
            }
        }
    }
}
