// A persistent linked list: an update never changes a node. It copies the nodes from the head
// down to the change and shares everything after it, so every earlier version stays intact.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// Every version of a list of integers. A version is nothing but the node it starts at.
/// Nodes are never changed once they are linked into a version. Setting, inserting or removing
/// at position i copies the i nodes before it and links the last copy to nodes that are
/// already there, which the new version then shares with the old one.
/// </summary>
public sealed class PersistentList
{
    private const string Rest = "rest"; // the link from a node to the rest of its list

    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly List<TracedNode?> _heads = [];
    private readonly List<TracedNode> _marked = []; // nodes the last operation marked

    public PersistentList(Tracer t, IReadOnlyList<int> values)
    {
        _t = t;
        _nodes = t.Nodes("versions", "tree");
        t.Legend("frontier", "New copy");
        t.Legend("tree", "Shared");
        TracedNode? head = null;
        for (int k = values.Count - 1; k >= 0; k--) // build from the back, each node in front of the last
        {
            TracedNode node = _nodes.Create(values[k]);
            if (head is not null)
            {
                node.SetChild(Rest, head);
            }
            head = node;
        }
        AddVersion(head);
    }

    /// <summary>How many nodes come before position <c>index</c>, and so must be copied.</summary>
    private static string Copying(int index) => index switch
    {
        0 => "no node before it, so nothing to copy",
        1 => "copy the node before it",
        _ => $"copy the {index} nodes before it",
    };

    /// <summary>The number of versions.</summary>
    public int Count => _heads.Count;

    /// <summary>The number of nodes in a version, untraced.</summary>
    public int Length(int version)
    {
        int length = 0;
        for (TracedNode? node = _heads[version]; node is not null; node = node.Child(Rest))
        {
            length++;
        }
        return length;
    }

    /// <summary>
    /// Copy the first <c>index</c> nodes of a version, linked in the same order. Returns the first
    /// copy, the last copy, and the old node at position <c>index</c>, where the copying stopped.
    /// </summary>
    private (TracedNode? First, TracedNode? Last, TracedNode? Old) CopyPrefix(int version, int index)
    {
        ClearMarks();
        TracedNode? first = null;
        TracedNode? last = null;
        TracedNode? old = _heads[version];
        _nodes.Pointer("old", old);
        for (int k = 0; k < index; k++)
        {
            int value = old!.Value();
            TracedNode copy = _nodes.Create(value);
            Mark(copy, "frontier");
            if (last is null)
            {
                first = copy;
            }
            else
            {
                last.SetChild(Rest, copy);
            }
            last = copy;
            old = old.Child(Rest);
            _nodes.Pointer("old", old);
        }
        return (first, last, old);
    }

    /// <summary>Link the copied nodes to <c>rest</c>, which the new version shares. Returns its first node.</summary>
    private TracedNode? Join(TracedNode? first, TracedNode? last, TracedNode? rest)
    {
        _nodes.Drop("old");
        if (rest is not null)
        {
            Mark(rest, "tree");
        }
        if (last is null)
        {
            return rest;
        }
        if (rest is not null)
        {
            last.SetChild(Rest, rest);
        }
        return first;
    }

    /// <summary>A new version with position <c>index</c> holding <c>value</c>. Returns its number, or -1.</summary>
    public int Set(int version, int index, int value)
    {
        if (index >= Length(version))
        {
            _t.Note($"v{version} has no position {index}");
            return -1;
        }
        _t.Note($"Set position {index} of v{version} to {value}: {Copying(index)}");
        (TracedNode? first, TracedNode? last, TracedNode? old) = CopyPrefix(version, index);
        TracedNode fresh = _nodes.Create(value);
        Mark(fresh, "frontier");
        if (last is null)
        {
            first = fresh;
        }
        else
        {
            last.SetChild(Rest, fresh);
        }
        return AddVersion(Join(first, fresh, old!.Child(Rest)));
    }

    /// <summary>A new version with <c>value</c> inserted before position <c>index</c>. Returns its number, or -1.</summary>
    public int Insert(int version, int index, int value)
    {
        if (index > Length(version))
        {
            _t.Note($"v{version} has no position {index}");
            return -1;
        }
        _t.Note($"Insert {value} at position {index} of v{version}: {Copying(index)}");
        (TracedNode? first, TracedNode? last, TracedNode? old) = CopyPrefix(version, index);
        TracedNode fresh = _nodes.Create(value);
        Mark(fresh, "frontier");
        if (last is null)
        {
            first = fresh;
        }
        else
        {
            last.SetChild(Rest, fresh);
        }
        return AddVersion(Join(first, fresh, old));
    }

    /// <summary>A new version without position <c>index</c>. Returns its number, or -1.</summary>
    public int Remove(int version, int index)
    {
        if (index >= Length(version))
        {
            _t.Note($"v{version} has no position {index}");
            return -1;
        }
        _t.Note($"Remove position {index} of v{version}: {Copying(index)}");
        (TracedNode? first, TracedNode? last, TracedNode? old) = CopyPrefix(version, index);
        return AddVersion(Join(first, last, old!.Child(Rest)));
    }

    /// <summary>The value at position <c>index</c> of a version: a walk from that version's first node.</summary>
    public int? Get(int version, int index)
    {
        ClearMarks();
        TracedNode? node = _heads[version];
        _nodes.Pointer("cur", node);
        for (int k = 0; k < index; k++)
        {
            if (node is null)
            {
                break;
            }
            node = node.Child(Rest);
            _nodes.Pointer("cur", node);
        }
        if (node is null)
        {
            _nodes.Drop("cur");
            _t.Note($"v{version} has no position {index}");
            return null;
        }
        int value = node.Value();
        Mark(node, "path");
        _nodes.Drop("cur");
        _t.Note($"Position {index} of v{version} holds {value}");
        return value;
    }

    /// <summary>A version's values from the front, untraced.</summary>
    public List<int> Values(int version)
    {
        var found = new List<int>();
        for (TracedNode? node = _heads[version]; node is not null; node = node.Child(Rest))
        {
            found.Add(node.Peek());
        }
        return found;
    }

    private int AddVersion(TracedNode? head)
    {
        int number = _heads.Count;
        _heads.Add(head);
        if (head != null)
        {
            // Name the versions that start at this node beside it.
            var names = new List<string>();
            for (int v = 0; v < _heads.Count; v++)
            {
                if (_heads[v] is { } other && other.Id == head.Id)
                {
                    names.Add($"v{v}");
                }
            }
            head.Note(string.Join(" ", names));
        }
        string shown = string.Join(" ", Values(number));
        _t.Set($"v{number}", shown != "" ? shown : "empty");
        return number;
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
        _marked.Clear();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToList();
        var lists = new PersistentList(t, values);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            int version = operation[1].GetInt32();
            if (version >= lists.Count)
            {
                t.Note($"There is no v{version}");
                continue;
            }
            switch (name)
            {
                case "set":
                    lists.Set(version, operation[2].GetInt32(), operation[3].GetInt32());
                    break;
                case "insert":
                    lists.Insert(version, operation[2].GetInt32(), operation[3].GetInt32());
                    break;
                case "remove":
                    lists.Remove(version, operation[2].GetInt32());
                    break;
                case "push_front":
                    lists.Insert(version, 0, operation[2].GetInt32());
                    break;
                case "pop_front":
                    lists.Remove(version, 0);
                    break;
                case "get":
                    lists.Get(version, operation[2].GetInt32());
                    break;
            }
        }
    }
}
