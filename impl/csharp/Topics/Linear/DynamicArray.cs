// Dynamic array: an array that grows by moving into a larger block when its block is full.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>
/// Values in one contiguous block of memory, with spare slots at the end for values still to come.
/// </summary>
public sealed class DynamicArray
{
    private readonly Tracer _t;
    // Two regions of memory. The values live in one of them; a move copies them to the other.
    private readonly TracedArray[] _blocks;
    private int _current;
    private int _capacity;
    private readonly int _factor; // multiply the capacity by this when full; 0 to add a fixed number of slots instead
    private readonly int _add;
    private readonly int _shrinkAt; // halve the block when only one slot in this many is used; 0 for never
    private int _copies;

    /// <summary>The number of values stored.</summary>
    public int Size { get; private set; }

    public DynamicArray(Tracer t, int capacity, int factor, int add, int shrinkAt, int largest)
    {
        _t = t;
        _blocks = [t.Array("block A", new int[largest]), t.Array("block B", new int[largest])];
        _capacity = capacity;
        _factor = factor;
        _add = add;
        _shrinkAt = shrinkAt;
        _blocks[0].Extent(0, capacity);
        _blocks[1].Extent(0, 0);
    }

    /// <summary>Add a value at the end. Usually one write; now and then a move first.</summary>
    public void Append(int value)
    {
        if (Size == _capacity)
        {
            _t.Note($"The block is full: {Size} of {_capacity} slots");
            Move(_factor > 0 ? _capacity * _factor : _capacity + _add);
        }
        _blocks[_current].Set(Size, value);
        Size++;
        _t.Set("size", Size);
    }

    /// <summary>Remove and return the last value.</summary>
    public int Pop()
    {
        TracedArray block = _blocks[_current];
        Size--;
        int value = block.Get(Size);
        block.Extent(Size, _capacity);
        _t.Set("size", Size);
        if (_shrinkAt > 0 && _capacity > 1 && Size * _shrinkAt <= _capacity)
        {
            _t.Note($"Only {Size} of {_capacity} slots are used: move to a smaller block");
            Move(_capacity / 2);
        }
        return value;
    }

    /// <summary>The value at position <c>i</c>: one read, wherever <c>i</c> is.</summary>
    public int Get(int i) => _blocks[_current].Get(i);

    /// <summary>Allocate a block with the new capacity, copy every value across, and free the old block.</summary>
    private void Move(int capacity)
    {
        TracedArray oldBlock = _blocks[_current];
        TracedArray newBlock = _blocks[1 - _current];
        newBlock.Extent(0, capacity);
        for (int i = 0; i < Size; i++)
        {
            newBlock.Set(i, oldBlock.Get(i));
        }
        _copies += Size;
        oldBlock.Extent(0, 0);
        _current = 1 - _current;
        _capacity = capacity;
        _t.Set("capacity", capacity);
        _t.Set("copies", _copies);
    }

    /// <summary>The values in order, untraced.</summary>
    public List<int> ToList()
    {
        var values = new List<int>();
        for (int i = 0; i < Size; i++)
        {
            values.Add(_blocks[_current].Peek(i));
        }
        return values;
    }

    /// <summary>The largest block the operations will need, found by counting without storing anything.</summary>
    public static int LargestCapacity(JsonElement operations, int capacity, int factor, int add, int shrinkAt)
    {
        int size = 0;
        int largest = capacity;
        foreach (JsonElement operation in operations.EnumerateArray())
        {
            string? name = operation[0].GetString();
            if (name == "append")
            {
                if (size == capacity)
                {
                    capacity = factor > 0 ? capacity * factor : capacity + add;
                    largest = Math.Max(largest, capacity);
                }
                size++;
            }
            else if (name == "pop" && size > 0)
            {
                size--;
                if (shrinkAt > 0 && capacity > 1 && size * shrinkAt <= capacity)
                {
                    capacity /= 2;
                }
            }
        }
        return largest;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int capacity = input.GetProperty("capacity").GetInt32();
        int factor = input.GetProperty("factor").GetInt32();
        int add = input.GetProperty("add").GetInt32();
        int shrinkAt = input.GetProperty("shrink_at").GetInt32();
        JsonElement operations = input.GetProperty("operations");
        int largest = LargestCapacity(operations, capacity, factor, add, shrinkAt);
        var items = new DynamicArray(t, capacity, factor, add, shrinkAt, largest);
        t.Set("size", 0);
        t.Set("capacity", capacity);
        t.Set("copies", 0);
        foreach (JsonElement operation in operations.EnumerateArray())
        {
            switch (operation[0].GetString())
            {
                case "append":
                    items.Append(operation[1].GetInt32());
                    break;
                case "pop":
                    if (items.Size > 0)
                    {
                        items.Pop();
                    }
                    break;
                default:
                    if (operation[1].GetInt32() < items.Size)
                    {
                        items.Get(operation[1].GetInt32());
                    }
                    break;
            }
        }
    }
}
