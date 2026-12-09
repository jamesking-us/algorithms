// Copying collection (Cheney's algorithm): copy the objects the roots refer to into an empty
// to-space, then sweep a scan pointer through to-space, copying whatever each copied object refers
// to. Each copy leaves a forwarding address behind, so an object is copied once however many
// pointers lead to it. What is left in from-space is garbage, and the whole space is free at once.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

/// <summary>Two semispaces of words. An object is a header word holding its number of pointer fields,
/// followed by the fields, each the address of another object in the same space or <see cref="Null"/>.</summary>
public sealed class Cheney
{
    /// <summary>A pointer to nothing.</summary>
    public const int Null = -1;

    private readonly Dictionary<int, string> _nameAt = [];
    private readonly bool[] _forwarded; // the tag that tells a forwarding address from a header
    private int _free; // the next free word in to-space

    public Cheney(Tracer t, JsonElement objects, JsonElement roots)
    {
        var address = new Dictionary<string, int>();
        int at = 0;
        foreach (JsonElement obj in objects.EnumerateArray())
        {
            address[obj[0].GetString()!] = at;
            at += 1 + obj[1].GetArrayLength();
        }
        var words = new List<int>();
        foreach (JsonElement obj in objects.EnumerateArray())
        {
            words.Add(obj[1].GetArrayLength());
            foreach (JsonElement target in obj[1].EnumerateArray())
            {
                words.Add(target.ValueKind == JsonValueKind.Null ? Null : address[target.GetString()!]);
            }
        }
        FromSpace = t.Array("from-space", words);
        ToSpace = t.Array("to-space", new int[words.Count]);
        Roots = t.Array("roots", roots.EnumerateArray()
            .Select(name => name.ValueKind == JsonValueKind.Null ? Null : address[name.GetString()!]).ToList());
        foreach (JsonElement obj in objects.EnumerateArray())
        {
            string name = obj[0].GetString()!;
            _nameAt[address[name]] = name;
            FromSpace.Range(name, address[name], address[name] + obj[1].GetArrayLength());
        }
        ToSpace.Extent(0, words.Count);
        _forwarded = new bool[words.Count];
    }

    public TracedArray FromSpace { get; }

    public TracedArray ToSpace { get; }

    public TracedArray Roots { get; }

    /// <summary>Evacuate everything reachable into to-space. Return the number of words copied.</summary>
    public int Collect()
    {
        for (int i = 0; i < Roots.Length; i++)
        {
            int root = Roots.Get(i);
            if (root != Null)
            {
                int moved = Forward(root);
                Roots.Set(i, moved);
            }
        }
        int scan = 0;
        ToSpace.Pointer("scan", scan);
        while (scan < _free)
        {
            // Between scan and free lie copied objects whose fields still point into from-space.
            int fields = ToSpace.Get(scan);
            for (int k = 1; k <= fields; k++)
            {
                int target = ToSpace.Get(scan + k);
                if (target != Null)
                {
                    int moved = Forward(target);
                    ToSpace.Set(scan + k, moved);
                }
            }
            for (int k = 0; k <= fields; k++)
            {
                ToSpace.Mark(scan + k, "visited");
            }
            scan += fields + 1;
            ToSpace.Pointer("scan", scan);
        }
        return _free;
    }

    /// <summary>The to-space address of the object at from-space address p, copying it if this is the first visit.</summary>
    private int Forward(int p)
    {
        if (_forwarded[p])
        {
            return FromSpace.Get(p); // copied already: its header now holds the new address
        }
        int next = _free;
        int fields = FromSpace.Get(p);
        ToSpace.Set(next, fields);
        for (int k = 1; k <= fields; k++)
        {
            int word = FromSpace.Get(p + k);
            ToSpace.Set(next + k, word);
        }
        _free = next + fields + 1;
        ToSpace.Pointer("free", _free);
        ToSpace.Range(_nameAt[p], next, next + fields);
        for (int k = 0; k <= fields; k++)
        {
            ToSpace.Mark(next + k, "frontier");
        }
        FromSpace.Set(p, next); // leave the forwarding address in the old header
        _forwarded[p] = true;
        FromSpace.Mark(p, "done");
        return next;
    }
}

public static class CopyingCollector
{
    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Copied, fields not yet scanned");
        t.Legend("visited", "Copied and scanned");
        t.Legend("done", "Forwarding address");
        var heap = new Cheney(t, input.GetProperty("objects"), input.GetProperty("roots"));
        int size = heap.FromSpace.Length;
        int copied = heap.Collect();
        t.Set("copied", $"{copied} of {size} words");
        t.Note($"Every reachable object is in to-space; the other {size - copied} words of from-space were garbage. The spaces now swap roles");
        heap.FromSpace.Extent(0, size);
    }
}
