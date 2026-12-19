// Hash array mapped trie: a persistent map. A key's hash is used two bits at a time, one pair per
// level of the tree, to choose one of four slots. A node stores only the children it has, in slot order,
// and a four-bit bitmap that says which slots those are: the child for a slot is found by counting the
// filled slots before it. Nodes are never changed. An insert copies the nodes on one path from the root
// and shares everything else, so an older version stays valid for as long as its root is kept.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>A map from short strings to integers, with every saved version still readable.</summary>
public sealed class HashArrayMappedTrie
{
    private const int Bits = 2; // hash bits used per level
    private const int Fan = 4; // slots per node: two bits choose one of four
    private const int Levels = 4; // the 8-bit hash is used up after four levels
    private const int BranchKind = 0, LeafKind = 1, ClashKind = 2; // the kinds of node

    /// <summary>The 32-bit FNV-1a hash of an ASCII string.</summary>
    public static long Fnv1a(string text)
    {
        long h = 2166136261;
        foreach (char ch in text)
        {
            h ^= ch;
            h = h * 16777619 % 4294967296;
        }
        return h;
    }

    /// <summary>The low eight bits of the hash: short, so that a path can be read and full collisions are easy to
    /// find.</summary>
    public static int ShortHash(string key) => (int)(Fnv1a(key) % 256);

    /// <summary>The two bits of the hash that choose a slot at this level: the lowest pair at the root.</summary>
    public static int SlotOf(int h, int level) => (h >> (Bits * level)) % Fan;

    /// <summary>How many bits are 1.</summary>
    public static int Popcount(int bits)
    {
        int count = 0;
        while (bits > 0)
        {
            count += bits % 2;
            bits /= 2;
        }
        return count;
    }

    /// <summary>The bitmap as four digits, slot 0 on the left, in the order the children are drawn.</summary>
    public static string BitmapText(int bitmap) =>
        string.Concat(Enumerable.Range(0, Fan).Select(slot => (bitmap >> slot & 1) != 0 ? "1" : "0"));

    /// <summary>The slots a hash chooses, level by level.</summary>
    public static string SlotsText(int h) => string.Join("-", Enumerable.Range(0, Levels).Select(level => SlotOf(h, level)));

    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly List<int> _kind = []; // by node number
    private readonly List<int> _bitmap = [];
    private readonly List<string> _key = [];
    private List<TracedNode> _marked = [];
    private readonly List<TracedNode> _saved = []; // the roots of the versions that are kept
    private TracedNode _root;

    public HashArrayMappedTrie(Tracer t)
    {
        _t = t;
        _nodes = t.Nodes("trie", "tree");
        _root = Branch(0, []);
        _nodes.Pointer("root", _root);
    }

    private TracedNode Enrol(TracedNode node, int kind, int bitmap, string key)
    {
        _kind.Add(kind);
        _bitmap.Add(bitmap);
        _key.Add(key);
        Mark(node, "frontier");
        return node;
    }

    /// <summary>A new node with a child for each 1 in the bitmap, in slot order.</summary>
    private TracedNode Branch(int bitmap, List<TracedNode> children)
    {
        TracedNode node = _nodes.Create(bitmap, BitmapText(bitmap));
        node.SetChildren(children);
        return Enrol(node, BranchKind, bitmap, "");
    }

    private TracedNode Leaf(string key, int value)
    {
        TracedNode node = _nodes.Create(value, key);
        node.Note($"{value}");
        return Enrol(node, LeafKind, 0, key);
    }

    /// <summary>A node for keys whose whole hashes are equal: a plain list, searched key by key.</summary>
    private TracedNode Clash(List<TracedNode> entries)
    {
        TracedNode node = _nodes.Create(0, "same");
        node.SetChildren(entries);
        return Enrol(node, ClashKind, 0, "");
    }

    /// <summary>Make a new version in which the key maps to the value. The old root is untouched.</summary>
    public void Insert(string key, int value)
    {
        ClearMarks();
        TracedNode old = _root;
        int firstNew = _kind.Count; // nodes numbered from here on are made by this insert
        _root = Put(old, key, value, ShortHash(key), 0);
        _nodes.Pointer("root", _root);
        Release(old);
        if (_saved.Contains(old))
        {
            foreach (TracedNode copy in _marked.ToList())
            {
                foreach (TracedNode child in copy.Children())
                {
                    if (child.Id < firstNew)
                    {
                        Mark(child, "tree"); // the old version has this subtree too
                    }
                }
            }
        }
    }

    /// <summary>A copy of the branch node, which is at the given level, with the key added or replaced below it.</summary>
    private TracedNode Put(TracedNode node, string key, int value, int h, int level)
    {
        int bitmap = _bitmap[node.Id];
        int bit = 1 << SlotOf(h, level);
        int index = Popcount(bitmap & (bit - 1)); // the filled slots before this one
        List<TracedNode> children = node.Children();
        if ((bitmap & bit) == 0)
        {
            children.Insert(index, Leaf(key, value));
            return Branch(bitmap | bit, children);
        }
        TracedNode child = children[index];
        if (_kind[child.Id] == BranchKind)
        {
            children[index] = Put(child, key, value, h, level + 1);
        }
        else if (_kind[child.Id] == LeafKind)
        {
            TracedNode added = Leaf(key, value);
            children[index] = _key[child.Id] == key ? added : Split(child, added, level + 1);
        }
        else
        {
            List<TracedNode> entries = child.Children().Where(entry => _key[entry.Id] != key).ToList();
            entries.Add(Leaf(key, value));
            children[index] = Clash(entries);
        }
        return Branch(bitmap, children);
    }

    /// <summary>A subtree for two leaves whose hashes agree on every level above the given one: branch until they
    /// part.</summary>
    private TracedNode Split(TracedNode old, TracedNode fresh, int level)
    {
        if (level == Levels)
        {
            return Clash([old, fresh]);
        }
        int a = SlotOf(ShortHash(_key[old.Id]), level);
        int b = SlotOf(ShortHash(_key[fresh.Id]), level);
        if (a == b)
        {
            TracedNode below = Split(old, fresh, level + 1);
            return Branch(1 << a, [below]);
        }
        return Branch((1 << a) | (1 << b), a < b ? [old, fresh] : [fresh, old]);
    }

    /// <summary>Keep the current version. Returns its number, counting from 1.</summary>
    public int Save()
    {
        _saved.Add(_root);
        _nodes.Pointer($"v{_saved.Count}", _root);
        return _saved.Count;
    }

    private static void Reach(TracedNode node, bool[] live)
    {
        if (!live[node.Id])
        {
            live[node.Id] = true;
            foreach (TracedNode child in node.Children())
            {
                Reach(child, live);
            }
        }
    }

    /// <summary>Free the nodes of a replaced root that no kept version and no newer root can reach.</summary>
    private void Release(TracedNode old)
    {
        bool[] live = new bool[_kind.Count];
        Reach(_root, live);
        foreach (TracedNode root in _saved)
        {
            Reach(root, live);
        }
        Sweep(old, live);
    }

    private void Sweep(TracedNode node, bool[] live)
    {
        if (!live[node.Id])
        {
            live[node.Id] = true; // freed: not to be visited again
            _nodes.Free(node);
            foreach (TracedNode child in node.Children())
            {
                Sweep(child, live);
            }
        }
    }

    /// <summary>The value of the key in a saved version, or in the current one (version 0). Null if it has none.</summary>
    public int? Get(string key, int version = 0)
    {
        ClearMarks();
        int h = ShortHash(key);
        TracedNode node = version == 0 ? _root : _saved[version - 1];
        int level = 0;
        while (_kind[node.Id] == BranchKind)
        {
            _nodes.Pointer("cur", node);
            int slot = SlotOf(h, level);
            int bitmap = _bitmap[node.Id];
            int bit = 1 << slot;
            if ((bitmap & bit) == 0)
            {
                Mark(node, "target");
                _t.Note($"Slot {slot} of bitmap {BitmapText(bitmap)} is 0: no key whose hash goes this way is stored");
                _nodes.Drop("cur");
                return null;
            }
            int index = Popcount(bitmap & (bit - 1));
            _t.Note($"Slot {slot} of bitmap {BitmapText(bitmap)} is 1, with {index} filled before it: follow child {index}");
            node = node.ChildAt(index);
            level++;
        }
        _nodes.Pointer("cur", node);
        List<TracedNode> entries = _kind[node.Id] == LeafKind ? [node] : node.Children();
        int? found = null;
        foreach (TracedNode entry in entries)
        {
            if (found is null && _key[entry.Id] == key)
            {
                Mark(entry, "path");
                found = entry.Value();
            }
        }
        if (found is null)
        {
            Mark(node, "target");
            _t.Note($"The hash leads here, but the key stored here is not \"{key}\"");
        }
        _nodes.Drop("cur");
        return found;
    }

    private void Mark(TracedNode node, string state)
    {
        node.Mark(state);
        _marked.Add(node);
    }

    private void ClearMarks()
    {
        foreach (TracedNode node in _marked)
        {
            node.Mark("idle");
        }
        _marked = [];
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "New node");
        t.Legend("tree", "Shared with the saved version");
        t.Legend("path", "Found");
        t.Legend("target", "Miss decided here");
        var hamt = new HashArrayMappedTrie(t);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string kind = operation[0].GetString()!;
            if (kind == "insert")
            {
                string key = operation[1].GetString()!;
                int value = operation[2].GetInt32();
                t.Note($"Insert \"{key}\" = {value}. Its hash chooses slots {SlotsText(ShortHash(key))}, one per level");
                hamt.Insert(key, value);
            }
            else if (kind == "save")
            {
                int version = hamt.Save();
                t.Note($"Keep this version as v{version}: from now on its nodes may be shared but never changed or freed");
            }
            else if (kind == "get")
            {
                string key = operation[1].GetString()!;
                int version = operation.GetArrayLength() > 2 ? operation[2].GetInt32() : 0;
                string where = version > 0 ? $"v{version}" : "the current version";
                t.Note($"Look up \"{key}\" in {where}. Its hash chooses slots {SlotsText(ShortHash(key))}");
                int? value = hamt.Get(key, version);
                t.Set($"\"{key}\" in {where}", value is null ? "none" : value.Value);
            }
        }
    }
}
