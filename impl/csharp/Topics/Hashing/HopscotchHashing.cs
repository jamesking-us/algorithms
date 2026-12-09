// Hopscotch hashing: open addressing in which every key lies within H buckets of its home.
// An insert finds a free bucket further on and hops it back, key by key, into that range.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// A set of non-negative integers, one key to a bucket, each within <c>reach</c> buckets of its home.
/// Each bucket also shows its key's distance from home, which is always less than <c>reach</c>.
/// </summary>
public sealed class HopscotchHashSet(Tracer t, int buckets, int reach)
{
    private readonly TracedBuckets _table = t.Buckets("table", buckets);

    public int Count { get; private set; }

    /// <summary>The hash function: the first bucket of the key's neighbourhood.</summary>
    public int Home(int key) => key % _table.Count;

    private int ShowHome(int key)
    {
        int n = _table.Count;
        int home = Home(key);
        int last = (home + reach - 1) % n;
        t.Set("hash", $"{key} mod {n} = {home}: neighbourhood {home} to {last}");
        return home;
    }

    /// <summary>The bucket holding the key, or -1. Looks in the key's neighbourhood and nowhere else.</summary>
    public int Find(int key)
    {
        int home = ShowHome(key);
        for (int distance = 0; distance < reach; distance++)
        {
            int bucket = (home + distance) % _table.Count;
            _table.Probe(bucket);
            if (_table.Size(bucket) == 1 && _table.Key(bucket, 0) == key)
            {
                return bucket;
            }
        }
        return -1;
    }

    public bool Contains(int key) => Find(key) != -1;

    /// <summary>Add a key. Returns false if it was already there or no free bucket can be brought near.</summary>
    public bool Add(int key)
    {
        if (Find(key) != -1)
        {
            return false;
        }
        int n = _table.Count;
        if (Count == n)
        {
            t.Note("The table is full");
            return false;
        }
        int home = Home(key);
        // Linear probing for the nearest free bucket, which may lie outside the neighbourhood.
        int distance = 0;
        int free = home;
        _table.Probe(free);
        while (_table.Size(free) == 1)
        {
            distance++;
            free = (home + distance) % n;
            _table.Probe(free);
        }
        while (distance >= reach)
        {
            t.Note($"Bucket {free} is free but {distance} from home: bring it nearer");
            int hop = HopBack(free);
            if (hop == 0)
            {
                t.Note($"No key before bucket {free} may move into it: the table would have to grow");
                return false;
            }
            free = (free - hop + n) % n;
            distance -= hop;
        }
        _table.Put(free, key, distance);
        Count++;
        return true;
    }

    /// <summary>
    /// Move a key from one of the H - 1 buckets before <c>free</c> into it, the furthest that may go.
    /// A key may move only if it stays within reach of its own home. Returns how far back the
    /// free bucket went, or 0 if no key could move.
    /// </summary>
    private int HopBack(int free)
    {
        int n = _table.Count;
        for (int back = reach - 1; back > 0; back--)
        {
            int bucket = (free - back + n) % n;
            _table.Probe(bucket);
            int resident = _table.Key(bucket, 0);
            int moved = _table.Value(bucket, 0) + back; // its distance from home after the move
            if (moved < reach)
            {
                t.Note($"Key {resident} moves from bucket {bucket} to {free}, {moved} from its home");
                _table.Remove(bucket, 0);
                _table.Put(free, resident, moved);
                return back;
            }
        }
        return 0;
    }

    /// <summary>Remove a key. Nothing else moves, and no tombstone is needed.</summary>
    public bool Remove(int key)
    {
        int bucket = Find(key);
        if (bucket == -1)
        {
            return false;
        }
        _table.Remove(bucket, 0);
        Count--;
        return true;
    }
}

public static class HopscotchHashing
{
    public static void Run(JsonElement input, Tracer t)
    {
        var keys = new HopscotchHashSet(t, input.GetProperty("buckets").GetInt32(), input.GetProperty("reach").GetInt32());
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
