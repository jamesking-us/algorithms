// A pairing heap: a min-heap as one multiway tree, tidied up by pairing the root's children when the root is removed.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A min-heap of distinct integers as one heap-ordered tree in which a node may have any number of children.
///
/// Two trees meld in one comparison: the root with the larger key becomes the first child of
/// the other. Insert and decrease-key are a meld each. Delete-min removes the root and must
/// meld its children back into one tree, which it does in two passes: meld them in pairs from
/// left to right, then meld the results from right to left. The tree hangs under the head H;
/// while the root is being replaced, the trees waiting to be melded hang there side by side.
/// </summary>
public sealed class PairingHeap(Tracer t, TracedNodes nodes)
{
    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = nodes;
    private readonly Dictionary<int, TracedNode?> _parent = [];  // by node number
    private readonly Dictionary<int, TracedNode> _byKey = [];    // to find the node an operation names
    private int _size;

    public TracedNode Head { get; } = nodes.Create(0, "H");
    public TracedNode? Root { get; private set; }

    /// <summary>Two trees become one: the root with the larger key becomes the first child of the other.</summary>
    private TracedNode Meld(TracedNode a, TracedNode b)
    {
        int aKey = a.Value();
        int bKey = b.Value();
        if (bKey < aKey)
        {
            (a, b) = (b, a);
        }
        a.SetChildren([b, .. a.Children()]);
        _parent[b.Id] = a;
        return a;
    }

    private void SetRoot(TracedNode? root)
    {
        Root = root;
        Head.SetChildren(root is null ? [] : [root]);
        _nodes.Pointer("root", root);
    }

    /// <summary>A new key is a tree of one node: meld it with the root.</summary>
    public void Insert(int key)
    {
        TracedNode node = _nodes.Create(key);
        _parent[node.Id] = null;
        _byKey[key] = node;
        if (Root is null)
        {
            SetRoot(node);
        }
        else
        {
            Head.SetChildren([Root, node]);
            SetRoot(Meld(Root, node));
        }
        _size++;
        _t.Set("size", _size);
    }

    /// <summary>Lower a key. Unless the node is the root, cut it out with its subtree and meld that with the root.</summary>
    public void DecreaseKey(int key, int smaller)
    {
        TracedNode x = _byKey[key];
        _byKey.Remove(key);
        _byKey[smaller] = x;
        x.SetValue(smaller);
        TracedNode? p = _parent[x.Id];
        if (p is null)
        {
            return;  // the root only gets smaller: the order holds
        }
        _t.Note($"Cut {smaller} from its parent {p.Peek()} and meld it with the root");
        p.SetChildren(p.Children().Where(child => child != x));
        _parent[x.Id] = null;
        Head.SetChildren([Root!, x]);
        SetRoot(Meld(Root!, x));
    }

    /// <summary>Remove the root, then meld its children back into one tree in two passes.</summary>
    public int? ExtractMin()
    {
        if (Root is null)
        {
            _t.Note("The heap is empty: nothing to extract");
            return null;
        }
        TracedNode top = Root;
        int key = top.Peek();
        _t.Set("extracted", key);
        _byKey.Remove(key);
        List<TracedNode> trees = top.Children();
        top.SetChildren([]);
        Head.SetChildren(trees);
        _nodes.Free(top);
        foreach (TracedNode tree in trees)
        {
            _parent[tree.Id] = null;
        }
        _size--;
        _t.Set("size", _size);
        if (trees.Count <= 1)
        {
            SetRoot(trees.Count == 0 ? null : trees[0]);  // nothing to pair
            return key;
        }

        // First pass, left to right: meld the first two trees, then the next two, and so on.
        _t.Note($"First pass: meld the {trees.Count} subtrees in pairs, from left to right");
        var paired = new List<TracedNode>();
        int i = 0;
        while (i + 1 < trees.Count)
        {
            _nodes.Pointer("a", trees[i]);
            _nodes.Pointer("b", trees[i + 1]);
            paired.Add(Meld(trees[i], trees[i + 1]));
            Head.SetChildren([.. paired, .. trees.Skip(i + 2)]);
            i += 2;
        }
        if (i < trees.Count)
        {
            paired.Add(trees[i]);  // an odd one out waits for the second pass
        }
        _nodes.Drop("a");
        _nodes.Drop("b");

        // Second pass, right to left: meld each tree into the one built from those after it.
        _t.Note($"Second pass: meld the {paired.Count} trees into one, from right to left");
        TracedNode whole = paired[^1];
        paired.RemoveAt(paired.Count - 1);
        while (paired.Count > 0)
        {
            _nodes.Pointer("a", paired[^1]);
            _nodes.Pointer("b", whole);
            TracedNode next = paired[^1];
            paired.RemoveAt(paired.Count - 1);
            whole = Meld(next, whole);
            Head.SetChildren([.. paired, whole]);
        }
        _nodes.Drop("a");
        _nodes.Drop("b");
        SetRoot(whole);
        return key;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedNodes nodes = t.Nodes("heap", "tree");
        var heap = new PairingHeap(t, nodes);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string? name = operation[0].GetString();
            if (name == "insert")
            {
                heap.Insert(operation[1].GetInt32());
            }
            else if (name == "extract_min")
            {
                heap.ExtractMin();
            }
            else if (name == "decrease")
            {
                heap.DecreaseKey(operation[1].GetInt32(), operation[2].GetInt32());
            }
        }
    }
}
