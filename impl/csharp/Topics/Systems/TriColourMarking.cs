// Tri-colour incremental marking: the collector marks a few objects at a time while the program
// (the mutator) keeps running. White objects are not reached yet, grey ones are reached but their
// fields are not yet scanned, and black ones are done. A write barrier stops the mutator from hiding
// a white object behind a black one, where the collector would never look.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

/// <summary>An object graph, its roots and the collector's colours, with the grey objects in a worklist.</summary>
public sealed class IncrementalCollector
{
    private enum Colour { White, Grey, Black }

    private readonly Tracer _t;
    private readonly string _barrier; // "none", "insertion" (Dijkstra) or "deletion" (Yuasa)
    private readonly TracedText _grey;
    private readonly List<TracedNode> _all = []; // every object, in order of allocation
    private readonly Dictionary<string, TracedNode> _named = [];
    private readonly List<string> _name = [];
    private readonly List<List<string>> _fields = []; // each object's fields, in order of first use
    private readonly List<Colour> _colour = [];
    private readonly List<TracedNode> _roots = [];
    private readonly Queue<TracedNode> _pending = new(); // the grey worklist, first in first out

    public IncrementalCollector(Tracer t, string barrier)
    {
        _t = t;
        _barrier = barrier;
        Objects = t.Nodes("heap", "tree");
        _grey = t.Text("grey worklist", "");
    }

    public TracedNodes Objects { get; }

    public TracedNode Allocate(string name)
    {
        TracedNode obj = Objects.Create(0, name);
        _all.Add(obj);
        _named[name] = obj;
        _name.Add(name);
        _fields.Add([]);
        _colour.Add(Colour.White);
        return obj;
    }

    public void Link(TracedNode holder, string field, TracedNode? target)
    {
        if (!_fields[holder.Id].Contains(field))
        {
            _fields[holder.Id].Add(field);
        }
        holder.SetChild(field, target);
    }

    /// <summary>Turn a white object grey: it is reachable, and its fields still need scanning.</summary>
    private void Shade(TracedNode? obj)
    {
        if (obj is null || _colour[obj.Id] != Colour.White)
        {
            return;
        }
        _colour[obj.Id] = Colour.Grey;
        obj.Mark("frontier");
        _pending.Enqueue(obj);
        _grey.Append(_name[obj.Id]);
    }

    /// <summary>Marking begins: every object a root refers to is grey, everything else white.</summary>
    public void Start()
    {
        foreach (TracedNode root in _roots)
        {
            Shade(root);
        }
    }

    /// <summary>One increment of marking: scan up to <paramref name="budget"/> grey objects. Return how many were scanned.</summary>
    public int Step(int budget)
    {
        _t.Enter("collector", [("budget", budget)]);
        int scanned = 0;
        while (scanned < budget && _pending.Count > 0)
        {
            TracedNode obj = _pending.Dequeue();
            _grey.Remove(0);
            foreach (string field in _fields[obj.Id])
            {
                Shade(obj.Child(field));
            }
            _colour[obj.Id] = Colour.Black;
            obj.Mark("visited");
            scanned++;
        }
        _t.Exit();
        return scanned;
    }

    /// <summary>The mutator runs <c>holder.field = target</c> while marking is under way, through the write barrier.</summary>
    public void Write(TracedNode holder, string field, TracedNode? target)
    {
        _t.Enter("mutator", [("write", $"{_name[holder.Id]}.{field} = {(target is null ? "null" : _name[target.Id])}")]);
        if (_barrier == "insertion")
        {
            Shade(target); // Dijkstra: never let a black object point to a white one
        }
        else if (_barrier == "deletion")
        {
            Shade(holder.Child(field)); // Yuasa: whatever was reachable when marking began stays so
        }
        Link(holder, field, target);
        if (target is not null && _colour[holder.Id] == Colour.Black && _colour[target.Id] == Colour.White)
        {
            _t.Note($"Black {_name[holder.Id]} now points to white {_name[target.Id]}, and the collector never scans a black object again");
        }
        _t.Exit();
    }

    /// <summary>Scan the remaining grey objects, then sweep: free every white object and turn black ones
    /// white for the next collection. Return the names of the objects freed.</summary>
    public List<string> Finish()
    {
        while (_pending.Count > 0)
        {
            Step(_pending.Count);
        }
        _t.Note("No grey objects are left, so marking is over. Sweep: free every object that is still white");
        bool[] reachable = Reachable();
        var freed = new List<string>();
        foreach (TracedNode obj in _all)
        {
            if (_colour[obj.Id] == Colour.White)
            {
                if (reachable[obj.Id])
                {
                    TracedNode holder = HolderOf(obj, reachable);
                    _t.Note($"{_name[obj.Id]} is still white, so it is freed, but {_name[holder.Id]} points to it: " +
                        "the program is left holding a dangling pointer");
                }
                obj.Mark("rejected");
                Objects.Free(obj);
                freed.Add(_name[obj.Id]);
            }
            else
            {
                _colour[obj.Id] = Colour.White;
                obj.Mark("idle");
            }
        }
        return freed;
    }

    /// <summary>Which objects the program can still reach from its roots, untraced.</summary>
    private bool[] Reachable()
    {
        bool[] seen = new bool[_all.Count];
        var pending = new Stack<TracedNode>(_roots);
        while (pending.Count > 0)
        {
            TracedNode obj = pending.Pop();
            if (seen[obj.Id])
            {
                continue;
            }
            seen[obj.Id] = true;
            foreach (string field in _fields[obj.Id])
            {
                if (obj.Child(field) is TracedNode target)
                {
                    pending.Push(target);
                }
            }
        }
        return seen;
    }

    /// <summary>The first reachable object, in allocation order, with a field that points to <paramref name="obj"/>.</summary>
    private TracedNode HolderOf(TracedNode obj, bool[] reachable)
    {
        foreach (TracedNode holder in _all)
        {
            if (reachable[holder.Id] && _fields[holder.Id].Any(field => holder.Child(field) == obj))
            {
                return holder;
            }
        }
        return obj;
    }

    public void AddRoot(TracedNode obj) => _roots.Add(obj);

    public TracedNode Named(string name) => _named[name];
}

public static class TriColourMarking
{
    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Grey");
        t.Legend("visited", "Black");
        t.Legend("rejected", "White: garbage");
        string barrier = input.GetProperty("barrier").GetString()!;
        var gc = new IncrementalCollector(t, barrier);
        foreach (JsonElement name in input.GetProperty("objects").EnumerateArray())
        {
            gc.Allocate(name.GetString()!);
        }
        foreach (JsonElement field in input.GetProperty("fields").EnumerateArray())
        {
            gc.Link(gc.Named(field[0].GetString()!), field[1].GetString()!, gc.Named(field[2].GetString()!));
        }
        foreach (JsonElement root in input.GetProperty("roots").EnumerateArray())
        {
            TracedNode obj = gc.Named(root[1].GetString()!);
            gc.AddRoot(obj);
            gc.Objects.Pointer(root[0].GetString()!, obj);
        }
        t.Set("write barrier", barrier);
        gc.Start();
        foreach (JsonElement step in input.GetProperty("steps").EnumerateArray())
        {
            switch (step[0].GetString())
            {
                case "mark":
                    gc.Step(step[1].GetInt32());
                    break;
                case "write":
                    TracedNode? target = step[3].ValueKind == JsonValueKind.Null ? null : gc.Named(step[3].GetString()!);
                    gc.Write(gc.Named(step[1].GetString()!), step[2].GetString()!, target);
                    break;
            }
        }
        List<string> freed = gc.Finish();
        t.Set("freed", freed.Count);
    }
}
