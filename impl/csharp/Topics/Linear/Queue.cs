// A queue: first in, first out. Built on singly linked nodes, it never fills up.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

public sealed class Queue(Tracer t)
{
    private readonly TracedNodes _nodes = t.Nodes("list", "list");
    private TracedNode? _front; // the oldest value: the next to leave
    private TracedNode? _back; // the newest value

    /// <summary>Add a value at the back. Constant time.</summary>
    public void Enqueue(int value)
    {
        TracedNode node = _nodes.Create(value);
        if (_back is null)
        {
            _front = node;
            _nodes.Pointer("front", _front);
        }
        else
        {
            _back.SetNext(node);
        }
        _back = node;
        _nodes.Pointer("back", _back);
    }

    /// <summary>Remove the value at the front and return it, or null if the queue is empty.</summary>
    public int? Dequeue()
    {
        TracedNode? node = _front;
        if (node is null)
        {
            t.Note("The queue is empty: dequeue refused");
            return null;
        }
        int value = node.Value();
        _front = node.Next;
        _nodes.Pointer("front", _front);
        if (_front is null)
        {
            _back = null;
            _nodes.Pointer("back", _back);
        }
        _nodes.Free(node);
        return value;
    }

    /// <summary>Return the value at the front without removing it, or null if the queue is empty.</summary>
    public int? Peek()
    {
        if (_front is null)
        {
            t.Note("The queue is empty: nothing to peek at");
            return null;
        }
        return _front.Value();
    }

    /// <summary>The values from front to back, untraced.</summary>
    public List<int> ToList()
    {
        var values = new List<int>();
        for (TracedNode? node = _front; node is not null; node = node.Next)
        {
            values.Add(node.Peek());
        }
        return values;
    }

    private static void Apply(Queue queue, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "enqueue":
                queue.Enqueue(operation[1].GetInt32());
                break;
            case "dequeue":
                queue.Dequeue();
                break;
            case "peek":
                queue.Peek();
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var queue = new Queue(t);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(queue, operation);
        }
    }
}
