// Cuckoo hashing: two tables and two hash functions. Every key is in one of its two homes,
// so a lookup reads at most two buckets; an insert makes room by pushing a key to its other home.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>A set of non-negative integers in two tables of the same size, one key to a bucket.</summary>
public sealed class CuckooHashSet(Tracer t, int buckets)
{
    /// <summary>Placements one insert may make before the tables are rebuilt.</summary>
    public const int MaxMoves = 6;

    private readonly TracedBuckets[] _tables = [t.Buckets("first table", buckets), t.Buckets("second table", buckets)];

    public int Count { get; private set; }

    /// <summary>The number of buckets in each table.</summary>
    public int Buckets => _tables[0].Count;

    /// <summary>The two hash functions: a key's home in the first table (0) and in the second (1).</summary>
    public int Home(int which, int key)
    {
        if (which == 0)
        {
            return key % Buckets;
        }
        return (key / Buckets) % Buckets;
    }

    /// <summary>Put both hash values of a key in the variables panel.</summary>
    private void ShowHomes(int key)
    {
        int n = Buckets;
        t.Set("h1", $"{key} mod {n} = {Home(0, key)}");
        t.Set("h2", $"({key} div {n}) mod {n} = {Home(1, key)}");
    }

    /// <summary>Which table holds the key, or -1. Reads the key's two homes and nothing else.</summary>
    private int Find(int key)
    {
        ShowHomes(key);
        for (int which = 0; which < 2; which++)
        {
            int bucket = Home(which, key);
            _tables[which].Probe(bucket);
            if (_tables[which].Size(bucket) == 1 && _tables[which].Key(bucket, 0) == key)
            {
                return which;
            }
        }
        return -1;
    }

    public bool Contains(int key) => Find(key) != -1;

    /// <summary>Add a key. Returns false if it was already there.</summary>
    public bool Add(int key)
    {
        if (Find(key) != -1)
        {
            return false;
        }
        int homeless = Place(key);
        if (homeless != -1)
        {
            Rebuild(homeless);
        }
        Count++;
        return true;
    }

    /// <summary>
    /// Put a key in its home in the first table, pushing out whatever is there.
    /// The key pushed out goes to its home in the other table, and so on. Returns -1 once a
    /// key lands in an empty bucket, or the key left without a bucket after MaxMoves placements.
    /// </summary>
    private int Place(int key)
    {
        int carried = key;
        int which = 0;
        for (int move = 0; move < MaxMoves; move++)
        {
            TracedBuckets table = _tables[which];
            int bucket = Home(which, carried);
            table.Probe(bucket);
            if (table.Size(bucket) == 0)
            {
                table.Put(bucket, carried);
                return -1;
            }
            int evicted = table.Key(bucket, 0);
            table.Remove(bucket, 0);
            table.Put(bucket, carried);
            carried = evicted;
            which = 1 - which;
            string name = which == 0 ? "first" : "second";
            t.Note($"{carried} is pushed out and goes to its home in the {name} table");
            ShowHomes(carried);
        }
        return carried;
    }

    /// <summary>Double both tables and place every key again, until every key has a bucket.</summary>
    private void Rebuild(int homeless)
    {
        List<int> keys = ToList();
        keys.Add(homeless);
        while (true)
        {
            t.Note($"{MaxMoves} placements and {homeless} still has no bucket: grow both tables to {2 * Buckets} buckets and place every key again");
            int size = 2 * Buckets;
            _tables[0].Resize(size);
            _tables[1].Resize(size);
            homeless = -1;
            foreach (int key in keys)
            {
                ShowHomes(key);
                homeless = Place(key);
                if (homeless != -1)
                {
                    break;
                }
            }
            if (homeless == -1)
            {
                return;
            }
        }
    }

    /// <summary>Remove a key. Returns false if it was not there.</summary>
    public bool Remove(int key)
    {
        int which = Find(key);
        if (which == -1)
        {
            return false;
        }
        _tables[which].Remove(Home(which, key), 0);
        Count--;
        return true;
    }

    /// <summary>Every key: the first table bucket by bucket, then the second. Untraced.</summary>
    public List<int> ToList()
    {
        var keys = new List<int>();
        foreach (TracedBuckets table in _tables)
        {
            for (int bucket = 0; bucket < table.Count; bucket++)
            {
                if (table.Size(bucket) == 1)
                {
                    keys.Add(table.PeekKey(bucket, 0));
                }
            }
        }
        return keys;
    }
}

public static class CuckooHashing
{
    public static void Run(JsonElement input, Tracer t)
    {
        var keys = new CuckooHashSet(t, input.GetProperty("buckets").GetInt32());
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
