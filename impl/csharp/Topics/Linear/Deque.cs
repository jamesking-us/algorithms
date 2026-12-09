// A deque (double-ended queue): values go in and out at both ends of a circular array.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

public sealed class Deque
{
    private readonly Tracer _t;
    private readonly int _capacity;
    private readonly TracedArray _items;
    private int _front; // index of the first value
    private int _back; // index of the slot just past the last value
    private int _count;

    public Deque(Tracer t, int capacity)
    {
        _t = t;
        _capacity = capacity;
        _items = t.Array("items", new int[capacity]);
        _items.Pointer("front", _front);
        _items.Pointer("back", _back);
        _t.Set("count", _count);
    }

    /// <summary>Add a value at the back. Refused when every slot is in use.</summary>
    public bool PushBack(int value)
    {
        if (_count == _capacity)
        {
            _t.Note("The deque is full: push refused");
            return false;
        }
        _items.Set(_back, value);
        _items.Mark(_back, "active");
        _back = (_back + 1) % _capacity;
        _items.Pointer("back", _back);
        _count++;
        _t.Set("count", _count);
        return true;
    }

    /// <summary>Add a value at the front. Refused when every slot is in use.</summary>
    public bool PushFront(int value)
    {
        if (_count == _capacity)
        {
            _t.Note("The deque is full: push refused");
            return false;
        }
        _front = (_front - 1 + _capacity) % _capacity; // before slot 0 comes the last slot
        _items.Pointer("front", _front);
        _items.Set(_front, value);
        _items.Mark(_front, "active");
        _count++;
        _t.Set("count", _count);
        return true;
    }

    /// <summary>Remove the first value and return it, or null if the deque is empty.</summary>
    public int? PopFront()
    {
        if (_count == 0)
        {
            _t.Note("The deque is empty: pop refused");
            return null;
        }
        int value = _items.Get(_front);
        _items.Mark(_front, "idle");
        _front = (_front + 1) % _capacity;
        _items.Pointer("front", _front);
        _count--;
        _t.Set("count", _count);
        return value;
    }

    /// <summary>Remove the last value and return it, or null if the deque is empty.</summary>
    public int? PopBack()
    {
        if (_count == 0)
        {
            _t.Note("The deque is empty: pop refused");
            return null;
        }
        _back = (_back - 1 + _capacity) % _capacity;
        _items.Pointer("back", _back);
        int value = _items.Get(_back);
        _items.Mark(_back, "idle");
        _count--;
        _t.Set("count", _count);
        return value;
    }

    /// <summary>The values from front to back, untraced.</summary>
    public List<int> ToList()
    {
        int[] slots = _items.ToArray();
        var values = new List<int>();
        for (int k = 0; k < _count; k++)
        {
            values.Add(slots[(_front + k) % _capacity]);
        }
        return values;
    }

    private static void Apply(Deque deque, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "push_front":
                deque.PushFront(operation[1].GetInt32());
                break;
            case "push_back":
                deque.PushBack(operation[1].GetInt32());
                break;
            case "pop_front":
                deque.PopFront();
                break;
            case "pop_back":
                deque.PopBack();
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var deque = new Deque(t, input.GetProperty("capacity").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(deque, operation);
        }
    }
}
