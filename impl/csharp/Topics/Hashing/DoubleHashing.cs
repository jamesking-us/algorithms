// Double hashing: open addressing in which a second hash function chooses each key's step,
// so keys that collide in their first bucket go on to different buckets.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// A set of non-negative integers in a table whose number of buckets is prime.
/// Key k is tried in buckets h1, h1 + h2, h1 + 2*h2, ... (mod m), with h1 = k mod m and
/// h2 = 1 + k mod (m - 1). The step h2 is never 0 and, m being prime, shares no factor with
/// m, so the sequence visits every bucket before it repeats.
/// </summary>
public sealed class DoubleHashingSet(Tracer t, int buckets)
{
    private readonly TracedBuckets _table = t.Buckets("table", buckets);
    private readonly bool[] _tombstone = new bool[buckets]; // buckets a key was removed from

    /// <summary>The number of keys.</summary>
    public int Count { get; private set; }

    /// <summary>The first hash: the bucket a key is tried in first.</summary>
    public int Home(int key) => key % _table.Count;

    /// <summary>The second hash: how far apart the buckets a key tries are. From 1 to m - 1.</summary>
    public int Step(int key) => 1 + key % (_table.Count - 1);

    /// <summary>
    /// Probe the key's sequence of buckets. Returns the bucket holding the key (or -1), and the
    /// bucket a new key should go in: the first tombstone passed, otherwise the empty bucket that
    /// ended the search; -1 if there is neither.
    /// </summary>
    private (int Found, int Free) Search(int key)
    {
        int m = _table.Count;
        int home = Home(key);
        int step = Step(key);
        t.Set("h1", $"{key} mod {m} = {home}");
        t.Set("h2", $"1 + {key} mod {m - 1} = {step}");
        int bucket = home;
        int free = -1;
        var sequence = new List<int>();
        for (int i = 0; i < m; i++)
        {
            _table.Probe(bucket);
            sequence.Add(bucket);
            t.Set("probe", $"({home} + {i} × {step}) mod {m} = {bucket}");
            t.Set("sequence", string.Join(", ", sequence));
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
            bucket = (bucket + step) % m;
        }
        t.Note($"All {m} buckets probed: there is no empty bucket to stop at");
        return (-1, free);
    }

    public bool Contains(int key)
    {
        (int found, _) = Search(key);
        return found != -1;
    }

    /// <summary>Add a key. Returns false if it was already there or the table is full.</summary>
    public bool Add(int key)
    {
        (int found, int free) = Search(key);
        if (found != -1)
        {
            return false;
        }
        if (free == -1)
        {
            t.Note($"No bucket is free: {key} cannot be added");
            return false;
        }
        if (_tombstone[free])
        {
            _tombstone[free] = false;
            _table.Mark(free, "idle"); // reuse the tombstone
        }
        _table.Put(free, key);
        Count++;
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
}

public static class DoubleHashing
{
    public static void Run(JsonElement input, Tracer t)
    {
        var keys = new DoubleHashingSet(t, input.GetProperty("buckets").GetInt32());
        t.Legend("rejected", "Tombstone");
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
