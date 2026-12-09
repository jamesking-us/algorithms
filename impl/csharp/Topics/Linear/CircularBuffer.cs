// A circular buffer: a queue in a fixed array whose two ends wrap around to the start.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

public sealed class CircularBuffer
{
    private readonly Tracer _t;
    private readonly int _capacity;
    private readonly TracedArray _items;
    private int _head; // index of the oldest value: the next to leave
    private int _tail; // index of the slot the next value goes into
    private int _count;

    public CircularBuffer(Tracer t, int capacity)
    {
        _t = t;
        _capacity = capacity;
        _items = t.Array("items", new int[capacity]);
        _items.Pointer("head", _head);
        _items.Pointer("tail", _tail);
        _t.Set("count", _count);
    }

    /// <summary>Store a value at the tail. Refused when every slot is in use.</summary>
    public bool Enqueue(int value)
    {
        if (_count == _capacity)
        {
            _t.Note("The buffer is full: enqueue refused");
            return false;
        }
        _items.Set(_tail, value);
        _items.Mark(_tail, "active");
        _tail = (_tail + 1) % _capacity; // past the last slot comes slot 0
        _items.Pointer("tail", _tail);
        _count++;
        _t.Set("count", _count);
        return true;
    }

    /// <summary>Take the oldest value from the head and return it, or null if the buffer is empty.</summary>
    public int? Dequeue()
    {
        if (_count == 0)
        {
            _t.Note("The buffer is empty: dequeue refused");
            return null;
        }
        int value = _items.Get(_head);
        _items.Mark(_head, "idle");
        _head = (_head + 1) % _capacity;
        _items.Pointer("head", _head);
        _count--;
        _t.Set("count", _count);
        return value;
    }

    /// <summary>The values from oldest to newest, untraced.</summary>
    public List<int> ToList()
    {
        int[] slots = _items.ToArray();
        var values = new List<int>();
        for (int k = 0; k < _count; k++)
        {
            values.Add(slots[(_head + k) % _capacity]);
        }
        return values;
    }

    private static void Apply(CircularBuffer buffer, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "enqueue":
                buffer.Enqueue(operation[1].GetInt32());
                break;
            case "dequeue":
                buffer.Dequeue();
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var buffer = new CircularBuffer(t, input.GetProperty("capacity").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(buffer, operation);
        }
    }
}
