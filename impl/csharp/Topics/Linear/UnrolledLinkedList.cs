// Unrolled linked list: a linked list whose nodes each hold a small array of values. A full node
// splits in two when a value is inserted into it; a node less than half full after a deletion borrows
// from or merges with the next one.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// Nodes in a chain, each holding between capacity / 2 and capacity values in order.
/// Only the last node may hold fewer. A node is drawn as its count, the number of values it holds,
/// with the values themselves in its note: the count is what a search reads to skip the node.
/// </summary>
public sealed class UnrolledLinkedList
{
    private readonly Tracer _t;
    private readonly int _capacity;
    private readonly int _half; // the fewest values a node other than the last should hold
    private readonly TracedNodes _nodes;
    private readonly List<List<int>> _values = []; // _values[node.Id]: the array the node holds
    private TracedNode? _head;

    /// <summary>The number of values held.</summary>
    public int Size { get; private set; }

    public UnrolledLinkedList(Tracer t, int capacity)
    {
        _t = t;
        _capacity = capacity;
        _half = capacity / 2;
        _nodes = t.Nodes("list", "list");
    }

    /// <summary>A node's values as its note shows them.</summary>
    private static string Spell(List<int> values) => string.Join(" ", values);

    /// <summary>A new node holding <paramref name="values"/>, not yet linked in.</summary>
    private TracedNode Create(List<int> values)
    {
        TracedNode node = _nodes.Create(values.Count);
        _values.Add([.. values]);
        node.Note(Spell(values));
        return node;
    }

    /// <summary>Replace the values <paramref name="node"/> holds, and its count.</summary>
    private void Store(TracedNode node, List<int> values)
    {
        _values[node.Id] = [.. values];
        node.SetValue(values.Count);
        node.Note(Spell(values));
    }

    /// <summary>
    /// The node that holds position <paramref name="index"/>, the node before it, and the position inside it.
    /// Whole nodes are skipped by their counts: no value in them is read. An index equal to the
    /// size finds the end of the last node.
    /// </summary>
    private (TracedNode? Before, TracedNode Node, int Index) Find(int index)
    {
        TracedNode? before = null;
        TracedNode node = _head!;
        _nodes.Pointer("cur", node);
        int count = node.Value();
        while (index > count || (index == count && node.Next is not null))
        {
            index -= count;
            before = node;
            node = node.Next!;
            _nodes.Pointer("cur", node);
            _t.Set("index", index);
            count = node.Value();
        }
        return (before, node, index);
    }

    /// <summary>Put <paramref name="value"/> in at position <paramref name="index"/>, splitting the node first if it is full.</summary>
    public void Insert(int index, int value)
    {
        _t.Set("index", index);
        if (_head is null)
        {
            _head = Create([value]);
            _nodes.Pointer("head", _head);
            Size++;
            return;
        }
        var (_, node, i) = Find(index);
        if (_values[node.Id].Count == _capacity)
        {
            // Full: the upper half of its values moves to a new node after it.
            List<int> full = _values[node.Id];
            TracedNode added = Create(full[_half..]);
            added.SetNext(node.Next);
            node.SetNext(added);
            Store(node, full[.._half]);
            if (i > _half)
            {
                node = added;
                i -= _half;
                _nodes.Pointer("cur", node);
            }
        }
        List<int> values = [.. _values[node.Id]];
        values.Insert(i, value);
        Store(node, values);
        Size++;
        _nodes.Drop("cur");
    }

    /// <summary>
    /// Take out the value at position <paramref name="index"/>. A node left less than half full borrows a value from
    /// the next node, or, if that one has none to spare, takes all of its values and frees it.
    /// </summary>
    public int Remove(int index)
    {
        _t.Set("index", index);
        var (before, node, i) = Find(index);
        List<int> values = [.. _values[node.Id]];
        int value = values[i];
        values.RemoveAt(i);
        Store(node, values);
        Size--;
        TracedNode? following = node.Next;
        if (values.Count < _half && following is not null)
        {
            List<int> more = _values[following.Id];
            if (more.Count > _half)
            {
                // Borrow: the next node's first value moves to the end of this one.
                Store(node, [.. values, more[0]]);
                Store(following, more[1..]);
            }
            else
            {
                // Merge: both fit in one node.
                Store(node, [.. values, .. more]);
                node.SetNext(following.Next);
                _nodes.Free(following);
            }
        }
        else if (values.Count == 0)
        {
            // The last node is empty: unlink it.
            if (before is null)
            {
                _head = null;
                _nodes.Pointer("head", null);
            }
            else
            {
                before.SetNext(null);
            }
            _nodes.Free(node);
        }
        _nodes.Drop("cur");
        return value;
    }

    /// <summary>The value at position <paramref name="index"/>: skip whole nodes, then look inside one.</summary>
    public int Get(int index)
    {
        _t.Set("index", index);
        var (_, node, i) = Find(index);
        int value = _values[node.Id][i];
        _nodes.Drop("cur");
        return value;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var items = new UnrolledLinkedList(t, input.GetProperty("capacity").GetInt32());
        t.Set("size", 0);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            switch (operation[0].GetString())
            {
                case "append":
                    items.Insert(items.Size, operation[1].GetInt32());
                    break;
                case "insert":
                    items.Insert(Math.Min(operation[1].GetInt32(), items.Size), operation[2].GetInt32());
                    break;
                case "remove":
                    if (operation[1].GetInt32() < items.Size)
                    {
                        items.Remove(operation[1].GetInt32());
                    }
                    break;
                default:
                    int position = operation[1].GetInt32();
                    if (position < items.Size)
                    {
                        int value = items.Get(position);
                        t.Note($"Position {position} holds {value}");
                    }
                    break;
            }
            t.Set("size", items.Size);
        }
    }
}
