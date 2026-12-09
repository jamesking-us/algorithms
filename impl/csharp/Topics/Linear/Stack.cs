// A stack: last in, first out. Built on an array of fixed capacity.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

public sealed class Stack
{
    private readonly Tracer _t;
    private readonly TracedArray _items;
    private int _top = -1; // index of the newest value; -1 when the stack is empty

    public Stack(Tracer t, int capacity)
    {
        _t = t;
        _items = t.Array("items", new int[capacity]);
    }

    /// <summary>Put a value on top. Refused when every slot is in use.</summary>
    public bool Push(int value)
    {
        if (_top == _items.Length - 1)
        {
            _t.Note("The stack is full: push refused");
            return false;
        }
        _top++;
        _items.Pointer("top", _top);
        _items.Set(_top, value);
        _items.Range("in use", 0, _top);
        return true;
    }

    /// <summary>Take the top value off and return it, or null if the stack is empty.</summary>
    public int? Pop()
    {
        if (_top == -1)
        {
            _t.Note("The stack is empty: pop refused");
            return null;
        }
        int value = _items.Get(_top);
        _top--; // the value stays in its slot, but the slot is no longer in use
        _items.Pointer("top", _top);
        _items.Range("in use", 0, _top);
        return value;
    }

    /// <summary>Return the top value without removing it, or null if the stack is empty.</summary>
    public int? Peek()
    {
        if (_top == -1)
        {
            _t.Note("The stack is empty: nothing to peek at");
            return null;
        }
        return _items.Get(_top);
    }

    /// <summary>The values from bottom to top, untraced.</summary>
    public List<int> ToList() => _items.ToArray().Take(_top + 1).ToList();

    private static void Apply(Stack stack, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "push":
                stack.Push(operation[1].GetInt32());
                break;
            case "pop":
                stack.Pop();
                break;
            case "peek":
                stack.Peek();
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var stack = new Stack(t, input.GetProperty("capacity").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(stack, operation);
        }
    }
}
