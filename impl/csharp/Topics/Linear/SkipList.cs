// A skip list: a sorted linked list with express lanes, built by tossing coins.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// Sorted keys in a linked list where some nodes also link far ahead.
/// Every node is on level 0. Each node is also on level 1 with probability one half, on
/// level 2 with probability one quarter, and so on, decided by coin tosses when it is made.
/// </summary>
public sealed class SkipList
{
    // The name of the link at each level. Level 0 is the ordinary list; the others are express lanes.
    private static readonly string[] Links = ["next", "L1", "L2", "L3"];

    private readonly Tracer _t;
    private readonly int _maxHeight;
    private readonly Prng _prng;
    private readonly TracedNodes _nodes;
    private readonly TracedNode _head;
    private int _height = 1;  // the number of levels in use

    public SkipList(Tracer t, int maxHeight, Prng prng)
    {
        _t = t;
        _maxHeight = maxHeight;
        _prng = prng;
        _nodes = t.Nodes("list", "list");
        // A node before every key, tall enough to start every lane.
        _head = _nodes.Create(0, "start");
        _nodes.Pointer("head", _head);
    }

    /// <summary>At each level, the last node whose key is less than <c>key</c>. Found from the top lane down.</summary>
    private TracedNode[] Predecessors(int key)
    {
        var before = new TracedNode[_maxHeight];
        Array.Fill(before, _head);
        TracedNode cur = _head;
        _nodes.Pointer("cur", cur);
        for (int level = _height - 1; level >= 0; level--)
        {
            _t.Set("level", level);
            TracedNode? ahead = cur.Child(Links[level]);
            while (ahead is not null && ahead.Value() < key)
            {
                cur = ahead;
                _nodes.Pointer("cur", cur);
                ahead = cur.Child(Links[level]);
            }
            before[level] = cur;
        }
        return before;
    }

    public bool Contains(int key)
    {
        TracedNode[] before = Predecessors(key);
        TracedNode? ahead = before[0].Next;
        _nodes.Drop("cur");
        return ahead is not null && ahead.Peek() == key;
    }

    /// <summary>Add a key at a height chosen by coin tosses. Returns false if it was already there.</summary>
    public bool Insert(int key)
    {
        TracedNode[] before = Predecessors(key);
        TracedNode? ahead = before[0].Next;
        if (ahead is not null && ahead.Peek() == key)
        {
            _nodes.Drop("cur");
            return false;
        }
        int height = TossHeight();
        _t.Set("height", height);
        if (height > _height)
        {
            _height = height;  // the lanes above start at the head, which `before` already holds
        }
        TracedNode node = _nodes.Create(key);
        for (int level = 0; level < height; level++)
        {
            TracedNode? after = before[level].Child(Links[level]);
            if (after is not null)
            {
                node.SetChild(Links[level], after);
            }
            before[level].SetChild(Links[level], node);
        }
        _nodes.Drop("cur");
        return true;
    }

    /// <summary>Unlink a key from every lane it is on. Returns false if it was not there.</summary>
    public bool Remove(int key)
    {
        TracedNode[] before = Predecessors(key);
        TracedNode? target = before[0].Next;
        if (target is null || target.Peek() != key)
        {
            _nodes.Drop("cur");
            return false;
        }
        for (int level = 0; level < _height; level++)
        {
            if (before[level].Child(Links[level]) != target)
            {
                break;
            }
            before[level].SetChild(Links[level], target.Child(Links[level]));
        }
        _nodes.Free(target);
        while (_height > 1 && _head.Child(Links[_height - 1]) is null)
        {
            _height--;
        }
        _nodes.Drop("cur");
        return true;
    }

    /// <summary>One level, and one more for each head tossed in a row, up to the limit.</summary>
    private int TossHeight()
    {
        int height = 1;
        while (height < _maxHeight && _prng.NextInt(2) == 1)
        {
            height++;
        }
        return height;
    }

    /// <summary>The keys in increasing order, untraced.</summary>
    public List<int> ToList()
    {
        var keys = new List<int>();
        for (TracedNode? node = _head.Next; node is not null; node = node.Next)
        {
            keys.Add(node.Peek());
        }
        return keys;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var items = new SkipList(t, input.GetProperty("max_height").GetInt32(), new Prng(input.GetProperty("seed").GetUInt64()));
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            int key = operation[1].GetInt32();
            switch (operation[0].GetString())
            {
                case "insert":
                    items.Insert(key);
                    break;
                case "contains":
                    items.Contains(key);
                    break;
                case "remove":
                    items.Remove(key);
                    break;
            }
        }
    }
}
