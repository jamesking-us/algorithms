// An LRU cache: a hash table finds a key at once, and a doubly linked list keeps the keys
// in order of use, so the least recently used one can be evicted when the cache is full.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// At most <c>capacity</c> keys with their values. Keys and values are integers.
/// A table entry holds a key, its value and the key's node in the list. The traced table
/// shows the first two; the nodes are kept beside it in <c>_nodeAt</c>.
/// </summary>
public sealed class LruCache(Tracer t, int capacity, int buckets)
{
    private readonly TracedBuckets _table = t.Buckets("table", buckets);
    private readonly List<TracedNode>[] _nodeAt = NoNodes(buckets); // _nodeAt[bucket][i] goes with entry i
    private readonly TracedNodes _nodes = t.Nodes("list", "list");
    private TracedNode? _head; // the most recently used key
    private TracedNode? _tail; // the least recently used key

    /// <summary>The number of keys in the cache.</summary>
    public int Size { get; private set; }

    private static List<TracedNode>[] NoNodes(int buckets)
    {
        var lists = new List<TracedNode>[buckets];
        for (int bucket = 0; bucket < buckets; bucket++)
        {
            lists[bucket] = [];
        }
        return lists;
    }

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

    /// <summary>The value cached for a key, or null. A hit makes the key the most recently used.</summary>
    public int? Get(int key)
    {
        int bucket = FindBucket(key);
        int i = Position(bucket, key);
        if (i == -1)
        {
            t.Note($"Miss: {key} is not in the cache");
            return null;
        }
        MoveToFront(_nodeAt[bucket][i]);
        return _table.Value(bucket, i);
    }

    /// <summary>Cache a value for a key, making the key the most recently used.</summary>
    public void Put(int key, int value)
    {
        int bucket = FindBucket(key);
        int i = Position(bucket, key);
        if (i != -1)
        {
            _table.SetValue(bucket, i, value);
            MoveToFront(_nodeAt[bucket][i]);
            return;
        }
        _table.Put(bucket, key, value);
        TracedNode node = _nodes.Create(key);
        _nodeAt[bucket].Add(node);
        PushFront(node);
        Size++;
        if (Size > capacity)
        {
            Evict();
        }
    }

    /// <summary>Link a new node in before the head.</summary>
    private void PushFront(TracedNode node)
    {
        if (_head is null)
        {
            _tail = node;
            _nodes.Pointer("tail", _tail);
        }
        else
        {
            node.SetNext(_head);
            _head.SetPrev(node);
        }
        _head = node;
        _nodes.Pointer("head", _head);
    }

    /// <summary>Unlink a node from where it is and link it in before the head. Nothing is searched for.</summary>
    private void MoveToFront(TracedNode node)
    {
        if (node == _head)
        {
            return;
        }
        TracedNode before = node.Prev!;
        TracedNode? after = node.Next;
        before.SetNext(after);
        if (after is null)
        {
            _tail = before;
            _nodes.Pointer("tail", _tail);
        }
        else
        {
            after.SetPrev(before);
        }
        node.SetPrev(null);
        node.SetNext(_head);
        _head!.SetPrev(node);
        _head = node;
        _nodes.Pointer("head", _head);
    }

    /// <summary>Drop the least recently used key: the one in the tail node.</summary>
    private void Evict()
    {
        t.Note("One key too many: evict the least recently used, at the tail");
        TracedNode node = _tail!;
        int key = node.Value();
        int bucket = FindBucket(key);
        int i = Position(bucket, key);
        _table.Remove(bucket, i);
        _nodeAt[bucket].RemoveAt(i);
        _tail = node.Prev;
        _nodes.Pointer("tail", _tail);
        if (_tail is null)
        {
            _head = null;
            _nodes.Pointer("head", _head);
        }
        else
        {
            _tail.SetNext(null);
        }
        _nodes.Free(node);
        Size--;
    }

    /// <summary>The keys from most to least recently used, untraced.</summary>
    public List<int> Keys()
    {
        var keys = new List<int>();
        for (TracedNode? node = _head; node is not null; node = node.Next)
        {
            keys.Add(node.Peek());
        }
        return keys;
    }

    /// <summary>Every (key, value) pair in the table, bucket by bucket, untraced.</summary>
    public List<(int Key, int Value)> Items()
    {
        var items = new List<(int Key, int Value)>();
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
        var cache = new LruCache(t, input.GetProperty("capacity").GetInt32(), input.GetProperty("buckets").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            switch (operation[0].GetString())
            {
                case "get":
                    cache.Get(operation[1].GetInt32());
                    break;
                case "put":
                    cache.Put(operation[1].GetInt32(), operation[2].GetInt32());
                    break;
            }
        }
    }
}
