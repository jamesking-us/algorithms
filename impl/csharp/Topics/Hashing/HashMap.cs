// A hash map with separate chaining, used to count how often each word of a text occurs.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// A map from words to counts. An entry stores the word's hash code as its key and the count
/// as its value. The word itself is only the label shown on screen, so entries are compared
/// by hash code.
/// </summary>
public sealed class ChainedHashMap(Tracer t, int buckets)
{
    private readonly TracedBuckets _table = t.Buckets("table", buckets);

    /// <summary>The number of entries.</summary>
    public int Count { get; private set; }

    /// <summary>A number computed from every letter of the word, in order.</summary>
    public static int HashOf(string word)
    {
        long h = 0;
        foreach (char letter in word)
        {
            // Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
            h = (h * 31 + letter) & 0x7fffffff;
        }
        return (int)h;
    }

    /// <summary>Reduce the hash code to a bucket number and go to that bucket.</summary>
    private int FindBucket(string word, int code)
    {
        int bucket = code % _table.Count;
        t.Set("hash", $"{word}: {code} mod {_table.Count} = {bucket}");
        _table.Probe(bucket);
        return bucket;
    }

    /// <summary>Where the entry with this hash code is in the bucket's chain, or -1.</summary>
    private int Position(int bucket, int code)
    {
        for (int i = 0; i < _table.Size(bucket); i++)
        {
            if (_table.Key(bucket, i) == code)
            {
                return i;
            }
        }
        return -1;
    }

    /// <summary>The count stored for a word, or null if the word has no entry.</summary>
    public int? Get(string word)
    {
        int code = HashOf(word);
        int bucket = FindBucket(word, code);
        int i = Position(bucket, code);
        if (i == -1)
        {
            t.Note($"No entry for {word}");
            return null;
        }
        return _table.Value(bucket, i);
    }

    /// <summary>Add one to a word's count, starting a new entry at 1. Returns the new count.</summary>
    public int Increment(string word)
    {
        int code = HashOf(word);
        int bucket = FindBucket(word, code);
        int i = Position(bucket, code);
        if (i == -1)
        {
            _table.Put(bucket, code, 1, label: word);
            Count++;
            return 1;
        }
        int value = _table.Value(bucket, i) + 1;
        _table.SetValue(bucket, i, value);
        return value;
    }

    /// <summary>Every (hash code, count) pair, bucket by bucket, untraced.</summary>
    public List<(int Code, int Count)> ToList()
    {
        var entries = new List<(int Code, int Count)>();
        for (int bucket = 0; bucket < _table.Count; bucket++)
        {
            for (int i = 0; i < _table.Size(bucket); i++)
            {
                entries.Add((_table.PeekKey(bucket, i), _table.Value(bucket, i)));
            }
        }
        return entries;
    }
}

public static class HashMap
{
    public static void Run(JsonElement input, Tracer t)
    {
        var counts = new ChainedHashMap(t, input.GetProperty("buckets").GetInt32());
        string text = input.GetProperty("text").GetString()!;
        foreach (string word in text.Split(' ', StringSplitOptions.RemoveEmptyEntries))
        {
            counts.Increment(word);
        }
        foreach (JsonElement word in input.GetProperty("lookups").EnumerateArray())
        {
            counts.Get(word.GetString()!);
        }
    }
}
