// A hash table with separate chaining: each bucket holds a list of the keys that hash to it.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>A set of non-negative integers.</summary>
public sealed class ChainedHashSet(Tracer t, int buckets)
{
    private const double MaxLoad = 1.0; // grow when there are more keys than buckets

    private readonly TracedBuckets _table = t.Buckets("table", buckets);
    private int _count;

    /// <summary>The hash function: which bucket a key belongs in.</summary>
    public int BucketOf(int key) => key % _table.Count;

    /// <summary>Where the key is in the bucket's chain, or -1. Compares one entry at a time.</summary>
    private int Position(int bucket, int key)
    {
        for (int i = 0; i < _table.Size(bucket); i++)
        {
            if (_table.Key(bucket, i) == key)
            {
                return i;
            }
        }
        return -1;
    }

    /// <summary>Hash the key and go to its bucket.</summary>
    private int FindBucket(int key)
    {
        int bucket = BucketOf(key);
        t.Set("hash", $"{key} mod {_table.Count} = {bucket}");
        _table.Probe(bucket);
        return bucket;
    }

    public bool Contains(int key)
    {
        int bucket = FindBucket(key);
        return Position(bucket, key) != -1;
    }

    /// <summary>Add a key. Returns false if it was already there.</summary>
    public bool Add(int key)
    {
        int bucket = FindBucket(key);
        if (Position(bucket, key) != -1)
        {
            return false;
        }
        _table.Put(bucket, key);
        _count++;
        if (_count > MaxLoad * _table.Count)
        {
            Grow();
        }
        return true;
    }

    /// <summary>Remove a key. Returns false if it was not there.</summary>
    public bool Remove(int key)
    {
        int bucket = FindBucket(key);
        int i = Position(bucket, key);
        if (i == -1)
        {
            return false;
        }
        _table.Remove(bucket, i);
        _count--;
        return true;
    }

    /// <summary>Double the number of buckets and put every key in its new bucket.</summary>
    private void Grow()
    {
        List<int> keys = ToList();
        t.Note("Too full: double the buckets and rehash every key");
        _table.Resize(2 * _table.Count);
        foreach (int key in keys)
        {
            _table.Put(BucketOf(key), key);
        }
    }

    /// <summary>Every key, bucket by bucket, untraced.</summary>
    public List<int> ToList()
    {
        var keys = new List<int>();
        for (int bucket = 0; bucket < _table.Count; bucket++)
        {
            for (int i = 0; i < _table.Size(bucket); i++)
            {
                keys.Add(_table.PeekKey(bucket, i));
            }
        }
        return keys;
    }
}

public static class HashTableChaining
{
    public static void Run(JsonElement input, Tracer t)
    {
        var keys = new ChainedHashSet(t, input.GetProperty("buckets").GetInt32());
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
