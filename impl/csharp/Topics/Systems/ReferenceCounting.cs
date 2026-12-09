// Reference counting: every object counts the references to it. Storing a reference adds one,
// overwriting or dropping one takes one away, and an object whose count falls to 0 is freed at
// once, which releases everything it refers to in turn. A cycle keeps its own counts above 0.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

/// <summary>Objects with named fields, and the program's variables that refer to them.</summary>
public sealed class RefCountedHeap
{
    private readonly Tracer _t;
    private readonly TracedNodes _objects;
    private readonly List<TracedNode> _live = []; // allocated objects, in order of creation
    private readonly Dictionary<string, TracedNode> _named = []; // the same, by name
    private readonly List<string> _name = []; // node id -> name
    private readonly List<int> _count = []; // node id -> reference count
    private readonly List<List<string>> _fields = []; // node id -> its fields, in order of first use
    private readonly List<HashSet<string>> _weak = []; // node id -> the fields that hold a weak reference
    private readonly Dictionary<string, TracedNode?> _variables = [];
    private readonly List<string> _order = []; // variable names in order of first use

    public RefCountedHeap(Tracer t)
    {
        _t = t;
        _objects = t.Nodes("heap", "tree");
    }

    /// <summary>A new object. Its count is 0 until something refers to it.</summary>
    public TracedNode Allocate(string name)
    {
        TracedNode obj = _objects.Create(0, name);
        _live.Add(obj);
        _named[name] = obj;
        _name.Add(name);
        _count.Add(0);
        _fields.Add([]);
        _weak.Add([]);
        return obj;
    }

    public void Retain(TracedNode? obj)
    {
        if (obj is null)
        {
            return;
        }
        _count[obj.Id]++;
        obj.Note($"rc={_count[obj.Id]}");
    }

    /// <summary>Take one reference away. At 0 the object is garbage: free it now.</summary>
    public void Release(TracedNode? obj)
    {
        if (obj is null)
        {
            return;
        }
        _count[obj.Id]--;
        obj.Note($"rc={_count[obj.Id]}");
        if (_count[obj.Id] == 0)
        {
            Free(obj);
        }
    }

    /// <summary>Release every strong reference the object holds, which may free more objects, then the object.</summary>
    public void Free(TracedNode obj)
    {
        _t.Enter("free", [("object", _name[obj.Id])]);
        foreach (string field in _fields[obj.Id])
        {
            TracedNode? target = obj.Child(field);
            if (target is not null && !_weak[obj.Id].Contains(field))
            {
                obj.SetChild(field, null);
                Release(target);
            }
        }
        ClearWeakReferencesTo(obj);
        _objects.Free(obj);
        _live.Remove(obj);
        _named.Remove(_name[obj.Id]);
        _t.Exit();
    }

    /// <summary>A weak reference does not keep its target alive; when the target goes, it becomes null.</summary>
    private void ClearWeakReferencesTo(TracedNode obj)
    {
        foreach (TracedNode holder in _live)
        {
            foreach (string field in _fields[holder.Id])
            {
                if (_weak[holder.Id].Contains(field) && holder.Child(field) == obj)
                {
                    holder.SetChild(field, null);
                }
            }
        }
    }

    /// <summary>variable = obj. Count the new reference before dropping the old one, so that x = x is safe.</summary>
    public void Assign(string variable, TracedNode? obj)
    {
        if (!_variables.ContainsKey(variable))
        {
            _order.Add(variable);
            _variables[variable] = null;
        }
        TracedNode? old = _variables[variable];
        Retain(obj);
        _variables[variable] = obj;
        _objects.Pointer(variable, obj);
        Release(old);
    }

    /// <summary>holder.field = obj. A weak reference is stored without counting it.</summary>
    public void Store(TracedNode holder, string field, TracedNode? obj, bool weak)
    {
        if (!_fields[holder.Id].Contains(field))
        {
            _fields[holder.Id].Add(field);
        }
        TracedNode? old = holder.Child(field);
        bool wasWeak = _weak[holder.Id].Contains(field);
        if (weak)
        {
            _weak[holder.Id].Add(field);
        }
        else
        {
            _weak[holder.Id].Remove(field);
            Retain(obj);
        }
        holder.SetChild(field, obj);
        if (!wasWeak)
        {
            Release(old);
        }
    }

    /// <summary>Objects still allocated that no variable can reach: a cycle keeps their counts up.</summary>
    public List<TracedNode> Leaked()
    {
        bool[] reached = new bool[_count.Count];
        var pending = new Stack<TracedNode>();
        foreach (string variable in _order)
        {
            if (_variables[variable] is TracedNode obj)
            {
                pending.Push(obj);
            }
        }
        while (pending.Count > 0)
        {
            TracedNode obj = pending.Pop();
            if (reached[obj.Id])
            {
                continue;
            }
            reached[obj.Id] = true;
            foreach (string field in _fields[obj.Id])
            {
                if (obj.Child(field) is TracedNode target)
                {
                    pending.Push(target);
                }
            }
        }
        return _live.Where(obj => !reached[obj.Id]).ToList();
    }

    public TracedNode Named(string name) => _named[name];

    public TracedNode? Variable(string name) => _variables.GetValueOrDefault(name);

    public string Name(TracedNode obj) => _name[obj.Id];
}

public static class ReferenceCounting
{
    /// <summary>Carry out one step of the program.</summary>
    public static void Execute(RefCountedHeap heap, JsonElement step)
    {
        string op = step[0].GetString()!;
        switch (op)
        {
            case "new": // variable = new Name
                heap.Assign(step[1].GetString()!, heap.Allocate(step[2].GetString()!));
                break;
            case "new_field": // Holder.field = new Name
                heap.Store(heap.Named(step[1].GetString()!), step[2].GetString()!, heap.Allocate(step[3].GetString()!), false);
                break;
            case "copy": // variable = other variable
                heap.Assign(step[1].GetString()!, heap.Variable(step[2].GetString()!));
                break;
            case "drop": // variable = null
                heap.Assign(step[1].GetString()!, null);
                break;
            case "store" or "weak": // Holder.field = Target or null
                TracedNode? target = step[3].ValueKind == JsonValueKind.Null ? null : heap.Named(step[3].GetString()!);
                heap.Store(heap.Named(step[1].GetString()!), step[2].GetString()!, target, op == "weak");
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Leaked");
        var heap = new RefCountedHeap(t);
        foreach (JsonElement step in input.GetProperty("program").EnumerateArray())
        {
            Execute(heap, step);
        }
        List<TracedNode> lost = heap.Leaked();
        foreach (TracedNode obj in lost)
        {
            obj.Mark("rejected");
        }
        if (lost.Count > 0)
        {
            string names = string.Join(", ", lost.Select(heap.Name));
            t.Note($"No variable reaches {names}, yet their counts are not 0: a cycle among them holds them up, so they are never freed");
        }
        t.Set("leaked", lost.Count);
    }
}
