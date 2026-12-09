// An LFU cache: when it is full, it evicts the key that has been used least often, and among
// those the one that has gone longest without being used. Every operation takes constant time.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// At most <c>capacity</c> keys with their values, for a capacity of at least 1. Keys and values are integers.
/// A table entry holds a key, its value, how often the key has been used, and the key's node.
/// The traced table shows the first two; the others are kept beside it in <c>_usesAt</c> and <c>_nodeAt</c>.
/// For every number of uses there is a doubly linked list of the keys used that often, from
/// the least to the most recently used. Each list starts with a header node that holds no
/// key, so that linking and unlinking never meet an empty list: <c>newer</c> links lead from the
/// header down the list and <c>parent</c> links lead back.
/// </summary>
public sealed class LfuCache
{
    private readonly Tracer _t;
    private readonly int _capacity;
    private readonly TracedBuckets _table;
    // _usesAt[bucket][i] and _nodeAt[bucket][i] go with entry i of the bucket.
    private readonly List<int>[] _usesAt;
    private readonly List<TracedNode>[] _nodeAt;
    private readonly TracedNodes _nodes;
    private readonly List<TracedNode> _headers = []; // _headers[u - 1] starts the list of the keys used u times
    private readonly List<TracedNode> _last = []; // _last[u - 1] ends that list: its header, while the list is empty
    private int _least; // the smallest number of uses of any key in the cache

    /// <summary>The number of keys in the cache.</summary>
    public int Size { get; private set; }

    public LfuCache(Tracer t, int capacity, int buckets)
    {
        _t = t;
        _capacity = capacity;
        _table = t.Buckets("table", buckets);
        _usesAt = new List<int>[buckets];
        _nodeAt = new List<TracedNode>[buckets];
        for (int bucket = 0; bucket < buckets; bucket++)
        {
            _usesAt[bucket] = [];
            _nodeAt[bucket] = [];
        }
        _nodes = t.Nodes("lists", "tree");
        AddList();
    }

    /// <summary>Start the list for one more use than the longest-used key has had so far.</summary>
    private void AddList()
    {
        int uses = _headers.Count + 1;
        TracedNode header = _nodes.Create(uses, $"×{uses}");
        _headers.Add(header);
        _last.Add(header);
    }

    /// <summary>Hash the key and go to its bucket.</summary>
    private int FindBucket(int key)
    {
        int bucket = key % _table.Count;
        _t.Set("hash", $"{key} mod {_table.Count} = {bucket}");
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

    /// <summary>The value cached for a key, or null. A hit counts as one more use of the key.</summary>
    public int? Get(int key)
    {
        int bucket = FindBucket(key);
        int i = Position(bucket, key);
        if (i == -1)
        {
            _t.Note($"Miss: {key} is not in the cache");
            return null;
        }
        Use(bucket, i);
        return _table.Value(bucket, i);
    }

    /// <summary>Cache a value for a key. Changing the value of a cached key counts as a use of it.</summary>
    public void Put(int key, int value)
    {
        int bucket = FindBucket(key);
        int i = Position(bucket, key);
        if (i != -1)
        {
            _table.SetValue(bucket, i, value);
            Use(bucket, i);
            return;
        }
        if (Size == _capacity)
        {
            Evict(); // before the new key goes in: with its single use, it would be the victim itself
        }
        _table.Put(bucket, key, value);
        TracedNode node = _nodes.Create(key);
        _usesAt[bucket].Add(1);
        _nodeAt[bucket].Add(node);
        Append(node, 1);
        SetLeast(1);
        Size++;
    }

    /// <summary>Count one more use of an entry: move its node to the end of the next list.</summary>
    private void Use(int bucket, int i)
    {
        TracedNode node = _nodeAt[bucket][i];
        int uses = _usesAt[bucket][i];
        TracedNode before = node.Parent!;
        TracedNode? after = node.Child("newer");
        if (uses == _headers.Count)
        {
            AddList();
        }
        Append(node, uses + 1); // join the next list first, then close the gap in the old one
        CloseGap(before, after, uses);
        if (after is not null)
        {
            node.SetChild("newer", null);
        }
        _usesAt[bucket][i] = uses + 1;
        if (uses == _least && _last[uses - 1] == _headers[uses - 1])
        {
            SetLeast(uses + 1); // that was the last of the least used keys
        }
    }

    /// <summary>Remember the smallest number of uses of any key.</summary>
    private void SetLeast(int uses)
    {
        if (uses != _least)
        {
            _least = uses;
            _t.Set("least uses", uses);
        }
    }

    /// <summary>Link a node in at the end of the list for <c>uses</c>: it is the most recently used key there.</summary>
    private void Append(TracedNode node, int uses)
    {
        TracedNode last = _last[uses - 1];
        last.SetChild("newer", node);
        node.SetParent(last);
        _last[uses - 1] = node;
    }

    /// <summary>Join the two neighbours of a node that leaves the list for <c>uses</c>. Nothing is searched for.</summary>
    private void CloseGap(TracedNode before, TracedNode? after, int uses)
    {
        before.SetChild("newer", after);
        if (after is null)
        {
            _last[uses - 1] = before;
        }
        else
        {
            after.SetParent(before);
        }
    }

    /// <summary>Drop the first key of the list for the smallest number of uses.</summary>
    private void Evict()
    {
        _t.Note("The cache is full: of the keys used least often, evict the least recently used");
        TracedNode node = _headers[_least - 1].Child("newer")!;
        node.Mark("rejected");
        int key = node.Value();
        int bucket = FindBucket(key);
        int i = Position(bucket, key);
        _table.Remove(bucket, i);
        _usesAt[bucket].RemoveAt(i);
        _nodeAt[bucket].RemoveAt(i);
        CloseGap(_headers[_least - 1], node.Child("newer"), _least);
        _nodes.Free(node);
        Size--;
    }

    /// <summary>For each number of uses from 1 up, its keys from least to most recently used. Untraced.</summary>
    public List<List<int>> KeysByUse()
    {
        var lists = new List<List<int>>();
        foreach (TracedNode header in _headers)
        {
            var keys = new List<int>();
            for (TracedNode? node = header.Child("newer"); node is not null; node = node.Child("newer"))
            {
                keys.Add(node.Peek());
            }
            lists.Add(keys);
        }
        return lists;
    }

    /// <summary>Every (key, value) pair in the table, bucket by bucket, untraced.</summary>
    public List<(int Key, int Value)> Items()
    {
        var items = new List<(int, int)>();
        for (int bucket = 0; bucket < _table.Count; bucket++)
        {
            for (int i = 0; i < _table.Size(bucket); i++)
            {
                items.Add((_table.PeekKey(bucket, i), _table.Value(bucket, i)));
            }
        }
        return items;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var cache = new LfuCache(t, input.GetProperty("capacity").GetInt32(), input.GetProperty("buckets").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            int key = operation[1].GetInt32();
            if (name == "get")
            {
                cache.Get(key);
            }
            else if (name == "put")
            {
                cache.Put(key, operation[2].GetInt32());
            }
        }
    }
}
