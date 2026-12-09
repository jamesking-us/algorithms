// A binary min-heap: a complete binary tree in an array, with the smallest value at the root.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A min-heap of integers with a fixed capacity. The children of items[i] are items[2i+1] and items[2i+2].
/// </summary>
public sealed class BinaryHeap
{
    private readonly Tracer _t;
    private readonly int _capacity;
    private readonly TracedArray _items;

    /// <summary>Start with the given values, in any order, and arrange them as a heap.</summary>
    public BinaryHeap(Tracer t, int capacity, int[] values)
    {
        _t = t;
        _capacity = capacity;
        Size = values.Length;
        _items = t.Array("items", values.Concat(new int[capacity - values.Length]), "heap");
        _items.Range("heap", 0, Size - 1);
        _t.Set("size", Size);
        if (Size > 1)
        {
            Heapify();
        }
    }

    public int Size { get; private set; }

    /// <summary>Floyd's construction: sift down every parent, from the last one back to the root.</summary>
    private void Heapify()
    {
        _t.Note("Heapify: sift down every parent, from the last one back to the root");
        for (int i = Size / 2 - 1; i >= 0; i--)
        {
            SiftDown(i);
        }
    }

    /// <summary>Add a value in the next free slot and let it rise. Refused when the heap is full.</summary>
    public bool Insert(int value)
    {
        if (Size == _capacity)
        {
            _t.Note("The heap is full: insert refused");
            return false;
        }
        _items.Set(Size, value);
        Size++;
        _items.Range("heap", 0, Size - 1);
        _t.Set("size", Size);
        SiftUp(Size - 1);
        return true;
    }

    /// <summary>The smallest value, which stays in the heap, or null if the heap is empty.</summary>
    public int? Peek()
    {
        if (Size == 0)
        {
            _t.Note("The heap is empty: nothing to peek at");
            return null;
        }
        return _items.Get(0);
    }

    /// <summary>Remove and return the smallest value, or null if the heap is empty.</summary>
    public int? ExtractMin()
    {
        if (Size == 0)
        {
            _t.Note("The heap is empty: extract_min refused");
            return null;
        }
        int smallest = _items.Get(0);
        _t.Set("extracted", smallest);
        int last = Size - 1;
        if (last > 0)
        {
            _items.Swap(0, last); // the last leaf takes the root's place
        }
        Size--;
        _items.Range("heap", 0, Size - 1);
        _items.Set(last, 0);
        _t.Set("size", Size);
        SiftDown(0);
        return smallest;
    }

    /// <summary>Let items[i] rise while it is smaller than its parent, items[(i-1)/2].</summary>
    private void SiftUp(int i)
    {
        while (i > 0)
        {
            int parent = (i - 1) / 2;
            if (!_items.Less(i, parent))
            {
                break;
            }
            _items.Swap(i, parent);
            i = parent;
        }
    }

    /// <summary>Let items[i] sink until neither child is smaller.</summary>
    private void SiftDown(int i)
    {
        while (2 * i + 1 < Size)
        {
            int child = 2 * i + 1;
            if (child + 1 < Size && _items.Less(child + 1, child))
            {
                child++; // the smaller of the two children
            }
            if (!_items.Less(child, i))
            {
                break;
            }
            _items.Swap(i, child);
            i = child;
        }
    }

    /// <summary>The values in array order, untraced.</summary>
    public int[] ToArray() => _items.ToArray()[..Size];

    private static void Apply(BinaryHeap heap, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "insert":
                heap.Insert(operation[1].GetInt32());
                break;
            case "extract_min":
                heap.ExtractMin();
                break;
            case "peek":
                heap.Peek();
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var heap = new BinaryHeap(t, input.GetProperty("capacity").GetInt32(), values);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(heap, operation);
        }
    }
}
