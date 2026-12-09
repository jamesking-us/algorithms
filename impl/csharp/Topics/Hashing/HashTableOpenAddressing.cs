// A hash table with open addressing: every key lives in the bucket array itself, and a
// collision is resolved by trying the next bucket (linear probing).
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>A set of non-negative integers.</summary>
public sealed class LinearProbingHashSet(Tracer t, int buckets)
{
    private const double MaxLoad = 0.5; // grow when more than half the buckets hold a key or a tombstone

    private readonly TracedBuckets _table = t.Buckets("table", buckets);
    private bool[] _tombstone = new bool[buckets]; // buckets a key was removed from

    /// <summary>The number of keys.</summary>
    public int Count { get; private set; }

    /// <summary>The number of buckets holding a key or a tombstone.</summary>
    public int Used { get; private set; }

    /// <summary>The hash function: the bucket a key is tried in first, its home.</summary>
    public int BucketOf(int key) => key % _table.Count;

    public bool IsTombstone(int bucket) => _tombstone[bucket];

    /// <summary>
    /// Probe bucket after bucket from the key's home. Returns the bucket holding the key (or -1),
    /// and the bucket a new key should go in: the first tombstone passed, otherwise the empty
    /// bucket that ended the search.
    /// </summary>
    private (int Found, int Free) Search(int key)
    {
        int bucket = BucketOf(key);
        t.Set("hash", $"{key} mod {_table.Count} = {bucket}");
        int free = -1;
        while (true)
        {
            _table.Probe(bucket);
            if (_table.Size(bucket) == 1)
            {
                if (_table.Key(bucket, 0) == key)
                {
                    return (bucket, free);
                }
            }
            else if (_tombstone[bucket])
            {
                t.Note("A tombstone: a key was removed here, so the search goes on");
                if (free == -1)
                {
                    free = bucket;
                }
            }
            else
            {
                return (-1, free != -1 ? free : bucket); // an empty bucket ends the search
            }
            bucket = (bucket + 1) % _table.Count;
        }
    }

    public bool Contains(int key)
    {
        (int found, _) = Search(key);
        return found != -1;
    }

    /// <summary>Add a key. Returns false if it was already there.</summary>
    public bool Add(int key)
    {
        (int found, int free) = Search(key);
        if (found != -1)
        {
            return false;
        }
        if (_tombstone[free])
        {
            _tombstone[free] = false;
            _table.Mark(free, "idle"); // reuse the tombstone
        }
        else
        {
            Used++;
        }
        _table.Put(free, key);
        Count++;
        if (Used > MaxLoad * _table.Count)
        {
            Grow();
        }
        return true;
    }

    /// <summary>Remove a key, leaving a tombstone. Returns false if it was not there.</summary>
    public bool Remove(int key)
    {
        (int found, _) = Search(key);
        if (found == -1)
        {
            return false;
        }
        _table.Remove(found, 0);
        _table.Mark(found, "rejected");
        _tombstone[found] = true;
        Count--;
        return true;
    }

    /// <summary>Double the number of buckets and put every key back. Tombstones are not kept.</summary>
    private void Grow()
    {
        List<int> keys = ToList();
        t.Note("More than half used: double the buckets and rehash every key");
        _table.Resize(2 * _table.Count);
        _tombstone = new bool[_table.Count];
        Used = keys.Count;
        foreach (int key in keys)
        {
            int bucket = BucketOf(key);
            while (_table.Size(bucket) == 1)
            {
                bucket = (bucket + 1) % _table.Count;
            }
            _table.Put(bucket, key);
        }
    }

    /// <summary>Every key, bucket by bucket, untraced.</summary>
    public List<int> ToList()
    {
        var keys = new List<int>();
        for (int bucket = 0; bucket < _table.Count; bucket++)
        {
            if (_table.Size(bucket) == 1)
            {
                keys.Add(_table.PeekKey(bucket, 0));
            }
        }
        return keys;
    }
}

public static class HashTableOpenAddressing
{
    public static void Run(JsonElement input, Tracer t)
    {
        var keys = new LinearProbingHashSet(t, input.GetProperty("buckets").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            int key = operation[1].GetInt32();
            switch (name)
            {
                case "add":
                    keys.Add(key);
                    break;
                case "contains":
                    keys.Contains(key);
                    break;
                case "remove":
                    keys.Remove(key);
                    break;
            }
        }
    }
}
