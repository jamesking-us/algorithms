// A static array: a block of slots of fixed capacity, of which the first `size` hold values.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

public sealed class StaticArray
{
    private readonly Tracer _t;
    private readonly TracedArray _items;
    private int _size;

    public StaticArray(Tracer t, int capacity, int[] values)
    {
        _t = t;
        _items = t.Array("items", values.Concat(new int[capacity - values.Length]));
        _size = values.Length;
        _items.Range("in use", 0, _size - 1);
        _t.Set("size", _size);
    }

    /// <summary>Return the value at an index, or null if no value is there. One step, wherever it is.</summary>
    public int? Get(int index)
    {
        if (index < 0 || index >= _size)
        {
            _t.Note($"Index {index} is out of range: get refused");
            return null;
        }
        return _items.Get(index);
    }

    /// <summary>Insert a value at an index. Every value from there on moves one slot right.</summary>
    public bool Insert(int index, int value)
    {
        if (_size == _items.Length)
        {
            _t.Note("The array is full: insert refused");
            return false;
        }
        if (index < 0 || index > _size)
        {
            _t.Note($"Index {index} is out of range: insert refused");
            return false;
        }
        _items.Pointer("index", index);
        for (int i = _size; i > index; i--) // from the right, so nothing is overwritten
        {
            int moved = _items.Get(i - 1);
            _items.Set(i, moved);
        }
        _items.Set(index, value);
        _size++;
        _items.Range("in use", 0, _size - 1);
        _t.Set("size", _size);
        _items.Pointer("index", -1);
        return true;
    }

    /// <summary>Remove the value at an index and return it. Every value after it moves one slot left.</summary>
    public int? Remove(int index)
    {
        if (index < 0 || index >= _size)
        {
            _t.Note($"Index {index} is out of range: remove refused");
            return null;
        }
        _items.Pointer("index", index);
        int removed = _items.Get(index);
        for (int i = index; i < _size - 1; i++)
        {
            int moved = _items.Get(i + 1);
            _items.Set(i, moved);
        }
        _size--; // the last slot keeps its old value, but it is no longer in use
        _items.Range("in use", 0, _size - 1);
        _t.Set("size", _size);
        _items.Pointer("index", -1);
        return removed;
    }

    /// <summary>The values in use, in order, untraced.</summary>
    public List<int> ToList() => _items.ToArray().Take(_size).ToList();

    private static void Apply(StaticArray array, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "get":
                array.Get(operation[1].GetInt32());
                break;
            case "insert":
                array.Insert(operation[1].GetInt32(), operation[2].GetInt32());
                break;
            case "remove":
                array.Remove(operation[1].GetInt32());
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var array = new StaticArray(t, input.GetProperty("capacity").GetInt32(), values);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(array, operation);
        }
    }
}
