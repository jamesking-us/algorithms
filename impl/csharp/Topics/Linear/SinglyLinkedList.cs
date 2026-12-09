// A singly linked list: nodes that each hold a value and a link to the next node.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

public sealed class SinglyLinkedList(Tracer t)
{
    private readonly TracedNodes _nodes = t.Nodes("list", "list");
    private TracedNode? _head;
    private TracedNode? _tail;

    /// <summary>Add a value at the head. Constant time.</summary>
    public void PushFront(int value)
    {
        TracedNode node = _nodes.Create(value);
        node.SetNext(_head);
        _head = node;
        _nodes.Pointer("head", _head);
        if (_tail is null)
        {
            _tail = node;
            _nodes.Pointer("tail", _tail);
        }
    }

    /// <summary>Add a value at the tail. Constant time, because the list remembers its tail.</summary>
    public void PushBack(int value)
    {
        TracedNode node = _nodes.Create(value);
        if (_tail is null)
        {
            _head = node;
            _nodes.Pointer("head", _head);
        }
        else
        {
            _tail.SetNext(node);
        }
        _tail = node;
        _nodes.Pointer("tail", _tail);
    }

    /// <summary>Return the first node holding the value, or null. Walks from the head.</summary>
    public TracedNode? Find(int value)
    {
        TracedNode? cur = _head;
        _nodes.Pointer("cur", cur);
        while (cur is not null && cur.Value() != value)
        {
            cur = cur.Next;
            _nodes.Pointer("cur", cur);
        }
        _nodes.Drop("cur");
        return cur;
    }

    /// <summary>Insert a value just after the first node holding <paramref name="target"/>.</summary>
    public bool InsertAfter(int target, int value)
    {
        TracedNode? node = Find(target);
        if (node is null)
        {
            return false;
        }
        TracedNode fresh = _nodes.Create(value);
        fresh.SetNext(node.Next); // first, so the rest of the list is never lost
        node.SetNext(fresh);
        if (_tail == node)
        {
            _tail = fresh;
            _nodes.Pointer("tail", _tail);
        }
        return true;
    }

    /// <summary>Unlink and release the first node holding the value.</summary>
    public bool Remove(int value)
    {
        TracedNode? prev = null;
        TracedNode? cur = _head;
        _nodes.Pointer("cur", cur);
        while (cur is not null && cur.Value() != value)
        {
            prev = cur;
            cur = cur.Next;
            _nodes.Pointer("prev", prev);
            _nodes.Pointer("cur", cur);
        }
        if (cur is not null)
        {
            if (prev is null)
            {
                _head = cur.Next;
                _nodes.Pointer("head", _head);
            }
            else
            {
                prev.SetNext(cur.Next);
            }
            if (_tail == cur)
            {
                _tail = prev;
                _nodes.Pointer("tail", _tail);
            }
            _nodes.Free(cur);
        }
        _nodes.Drop("prev");
        _nodes.Drop("cur");
        return cur is not null;
    }

    /// <summary>Reverse the list in place by turning every link around.</summary>
    public void Reverse()
    {
        TracedNode? prev = null;
        TracedNode? cur = _head;
        _tail = _head;
        _nodes.Pointer("tail", _tail);
        while (cur is not null)
        {
            _nodes.Pointer("prev", prev);
            _nodes.Pointer("cur", cur);
            TracedNode? following = cur.Next;
            cur.SetNext(prev);
            prev = cur;
            cur = following;
        }
        _head = prev;
        _nodes.Pointer("head", _head);
        _nodes.Drop("prev");
        _nodes.Drop("cur");
    }

    /// <summary>The values from head to tail, untraced.</summary>
    public List<int> ToList()
    {
        var values = new List<int>();
        for (TracedNode? node = _head; node is not null; node = node.Next)
        {
            values.Add(node.Peek());
        }
        return values;
    }

    private static void Apply(SinglyLinkedList items, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "push_front":
                items.PushFront(operation[1].GetInt32());
                break;
            case "push_back":
                items.PushBack(operation[1].GetInt32());
                break;
            case "find":
                items.Find(operation[1].GetInt32());
                break;
            case "insert_after":
                items.InsertAfter(operation[1].GetInt32(), operation[2].GetInt32());
                break;
            case "remove":
                items.Remove(operation[1].GetInt32());
                break;
            case "reverse":
                items.Reverse();
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var items = new SinglyLinkedList(t);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(items, operation);
        }
    }
}
