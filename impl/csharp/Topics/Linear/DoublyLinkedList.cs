// A doubly linked list: nodes that each hold a value and links to both neighbours.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

public sealed class DoublyLinkedList(Tracer t)
{
    private readonly TracedNodes _nodes = t.Nodes("list", "list");
    private TracedNode? _head;
    private TracedNode? _tail;

    /// <summary>Add a value at the head. Constant time.</summary>
    public void PushFront(int value)
    {
        TracedNode node = _nodes.Create(value);
        if (_head is null)
        {
            _tail = node;
            _nodes.Pointer("tail", _tail);
        }
        else
        {
            node.SetNext(_head); // the new node's own link first
            _head.SetPrev(node);
        }
        _head = node;
        _nodes.Pointer("head", _head);
    }

    /// <summary>Add a value at the tail. Constant time.</summary>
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
            node.SetPrev(_tail); // the new node's own link first
            _tail.SetNext(node);
        }
        _tail = node;
        _nodes.Pointer("tail", _tail);
    }

    /// <summary>Remove the head and return its value, or null if the list is empty. Constant time.</summary>
    public int? PopFront()
    {
        TracedNode? node = _head;
        if (node is null)
        {
            t.Note("The list is empty: nothing to pop");
            return null;
        }
        int value = node.Value();
        Unlink(node);
        return value;
    }

    /// <summary>Remove the tail and return its value, or null if the list is empty. Constant time.</summary>
    public int? PopBack()
    {
        TracedNode? node = _tail;
        if (node is null)
        {
            t.Note("The list is empty: nothing to pop");
            return null;
        }
        int value = node.Value();
        Unlink(node);
        return value;
    }

    /// <summary>Walk from the head to the first node holding the value. Leaves <c>cur</c> showing.</summary>
    public TracedNode? Find(int value)
    {
        TracedNode? cur = _head;
        _nodes.Pointer("cur", cur);
        while (cur is not null && cur.Value() != value)
        {
            cur = cur.Next;
            _nodes.Pointer("cur", cur);
        }
        return cur;
    }

    /// <summary>Insert a value just after the first node holding <paramref name="target"/>.</summary>
    public bool InsertAfter(int target, int value)
    {
        TracedNode? node = Find(target);
        if (node is not null)
        {
            TracedNode fresh = _nodes.Create(value);
            TracedNode? after = node.Next;
            fresh.SetPrev(node); // the new node's two links first:
            fresh.SetNext(after); // so far nothing in the list has changed
            node.SetNext(fresh);
            if (after is null)
            {
                _tail = fresh;
                _nodes.Pointer("tail", _tail);
            }
            else
            {
                after.SetPrev(fresh);
            }
        }
        _nodes.Drop("cur");
        return node is not null;
    }

    /// <summary>Unlink and release the first node holding the value.</summary>
    public bool Remove(int value)
    {
        TracedNode? node = Find(value);
        if (node is not null)
        {
            Unlink(node);
        }
        _nodes.Drop("cur");
        return node is not null;
    }

    /// <summary>Take a node out of the list. It knows both neighbours, so nothing is searched for.</summary>
    public void Unlink(TracedNode node)
    {
        TracedNode? before = node.Prev;
        TracedNode? after = node.Next;
        if (before is null)
        {
            _head = after;
            _nodes.Pointer("head", _head);
        }
        else
        {
            before.SetNext(after);
        }
        if (after is null)
        {
            _tail = before;
            _nodes.Pointer("tail", _tail);
        }
        else
        {
            after.SetPrev(before);
        }
        _nodes.Free(node);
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

    private static void Apply(DoublyLinkedList items, JsonElement operation)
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
            case "pop_front":
                items.PopFront();
                break;
            case "pop_back":
                items.PopBack();
                break;
            case "insert_after":
                items.InsertAfter(operation[1].GetInt32(), operation[2].GetInt32());
                break;
            case "remove":
                items.Remove(operation[1].GetInt32());
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var items = new DoublyLinkedList(t);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(items, operation);
        }
    }
}
