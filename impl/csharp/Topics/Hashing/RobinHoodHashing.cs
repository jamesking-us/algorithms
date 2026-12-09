// Robin Hood hashing: open addressing where a key far from its home takes the bucket of a
// key that is closer to its own, so that no key ends up much further away than the rest.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// A set of non-negative integers in a fixed number of buckets.
/// Each bucket holds at most one key, and with it the key's distance from its home
/// bucket: how many buckets past the one its hash names it had to go.
/// </summary>
public sealed class RobinHoodHashSet(Tracer t, int buckets)
{
    private readonly TracedBuckets _table = t.Buckets("table", buckets);

    public int Count { get; private set; }

    /// <summary>The hash function: the bucket a key is tried in first.</summary>
    public int Home(int key) => key % _table.Count;

    /// <summary>The bucket holding the key, or -1. Stops as soon as the key could not be further on.</summary>
    private int Find(int key)
    {
        int bucket = Home(key);
        t.Set("hash", $"{key} mod {_table.Count} = {bucket}");
        int distance = 0;
        while (distance < _table.Count)
        {
            _table.Probe(bucket);
            if (_table.Size(bucket) == 0)
            {
                return -1;
            }
            if (_table.Key(bucket, 0) == key)
            {
                return bucket;
            }
            if (_table.Value(bucket, 0) < distance)
            {
                t.Note($"{_table.PeekKey(bucket, 0)} is nearer its home than {key} would be here, so {key} cannot be further on");
                return -1;
            }
            bucket = (bucket + 1) % _table.Count;
            distance++;
        }
        return -1;
    }

    public bool Contains(int key) => Find(key) != -1;

    /// <summary>Add a key. Returns false if it was already there or the table is full.</summary>
    public bool Add(int key)
    {
        if (Count == _table.Count)
        {
            t.Note("The table is full");
            return false;
        }
        int bucket = Home(key);
        t.Set("hash", $"{key} mod {_table.Count} = {bucket}");
        int carried = key;
        int distance = 0;
        while (true)
        {
            _table.Probe(bucket);
            if (_table.Size(bucket) == 0)
            {
                _table.Put(bucket, carried, distance);
                Count++;
                return true;
            }
            int resident = _table.Key(bucket, 0);
            if (resident == carried)
            {
                return false;
            }
            int residentDistance = _table.Value(bucket, 0);
            if (residentDistance < distance)
            {
                // Take from the rich and give to the poor: the key further from home gets the bucket.
                t.Note($"{resident} is {residentDistance} from home and {carried} is {distance}: {carried} takes the bucket and {resident} moves on");
                _table.Remove(bucket, 0);
                _table.Put(bucket, carried, distance);
                carried = resident;
                distance = residentDistance;
            }
            bucket = (bucket + 1) % _table.Count;
            distance++;
        }
    }

    /// <summary>Remove a key and close the gap by moving the keys after it one bucket back.</summary>
    public bool Remove(int key)
    {
        int bucket = Find(key);
        if (bucket == -1)
        {
            return false;
        }
        _table.Remove(bucket, 0);
        Count--;
        int following = (bucket + 1) % _table.Count;
        while (_table.Size(following) == 1 && _table.Value(following, 0) > 0)
        {
            int moved = _table.PeekKey(following, 0);
            int distance = _table.Value(following, 0);
            _table.Remove(following, 0);
            _table.Put(bucket, moved, distance - 1);
            bucket = following;
            following = (bucket + 1) % _table.Count;
        }
        return true;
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

public static class RobinHoodHashing
{
    public static void Run(JsonElement input, Tracer t)
    {
        var keys = new RobinHoodHashSet(t, input.GetProperty("buckets").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            int key = operation[1].GetInt32();
            switch (operation[0].GetString())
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
