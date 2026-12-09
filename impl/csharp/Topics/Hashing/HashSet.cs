// What a hash set is for: asking "have I seen this value before?" without searching a list.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>A set of non-negative integers: a hash table with separate chaining.</summary>
public sealed class IntHashSet(Tracer t, int buckets)
{
    private readonly TracedBuckets _table = t.Buckets("set", buckets);

    /// <summary>The number of keys.</summary>
    public int Count { get; private set; }

    /// <summary>Hash the key and go to its bucket.</summary>
    private int FindBucket(int key)
    {
        int bucket = key % _table.Count;
        t.Set("hash", $"{key} mod {_table.Count} = {bucket}");
        _table.Probe(bucket);
        return bucket;
    }

    /// <summary>Where the key is in the bucket's chain, or -1.</summary>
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
        Count++;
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
        Count--;
        return true;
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

public static class HashSet
{
    /// <summary>Copy the values of a to result, keeping only the first occurrence of each.</summary>
    public static void Unique(TracedArray a, IntHashSet seen, TracedList result)
    {
        for (int i = 0; i < a.Length; i++)
        {
            a.Pointer("i", i);
            int value = a.Get(i);
            if (seen.Add(value))
            {
                result.Append(value);
                a.Mark(i, "path");
            }
            else
            {
                a.Mark(i, "rejected"); // seen before
            }
        }
        a.Pointer("i", -1);
    }

    /// <summary>Put the values found in both a and b in result, each one once, in the order of b.</summary>
    public static void Intersection(TracedArray a, TracedArray b, IntHashSet seen, TracedList result)
    {
        for (int i = 0; i < a.Length; i++)
        {
            a.Pointer("i", i);
            int value = a.Get(i);
            seen.Add(value);
        }
        a.Pointer("i", -1);
        for (int j = 0; j < b.Length; j++)
        {
            b.Pointer("j", j);
            int value = b.Get(j);
            if (seen.Remove(value)) // taken out, so a repeat in b is not reported again
            {
                result.Append(value);
                b.Mark(j, "path");
            }
            else
            {
                b.Mark(j, "rejected");
            }
        }
        b.Pointer("j", -1);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedArray a = t.Array("a", input.GetProperty("a"));
        int buckets = input.GetProperty("buckets").GetInt32();
        switch (input.GetProperty("task").GetString())
        {
            case "unique":
            {
                var seen = new IntHashSet(t, buckets);
                Unique(a, seen, t.List("result"));
                break;
            }
            case "intersection":
            {
                TracedArray b = t.Array("b", input.GetProperty("b"));
                var seen = new IntHashSet(t, buckets);
                Intersection(a, b, seen, t.List("result"));
                break;
            }
        }
    }
}
