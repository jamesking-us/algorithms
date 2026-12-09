// A d-ary min-heap: a complete tree in an array in which every node has up to d children.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A min-heap of integers with a fixed capacity. The children of items[i] are items[d*i+1] to items[d*i+d].
///
/// The array is the heap. The tree below it draws the same values in the same places, so
/// that the shape is visible: node i of the tree always shows items[i].
/// </summary>
public sealed class DAryHeap
{
    private readonly Tracer _t;
    private readonly int _d;
    private readonly int _capacity;
    private readonly TracedArray _items;
    private readonly TracedNodes _tree;
    private readonly List<TracedNode> _shown = [];  // the tree node that shows each slot

    /// <summary>Start with the given values, in any order, and arrange them as a heap.</summary>
    public DAryHeap(Tracer t, int d, int capacity, int[] values)
    {
        _t = t;
        _d = d;
        _capacity = capacity;
        Size = values.Length;
        _items = t.Array("items", values.Concat(new int[capacity - values.Length]));
        _tree = t.Nodes("tree", "tree");
        _items.Extent(Size, capacity);
        _items.Range("heap", 0, Size - 1);
        for (int i = 0; i < Size; i++)
        {
            Grow(i);
        }
        ShowSize();
        if (Size > 1)
        {
            Heapify();
        }
    }

    public int Size { get; private set; }

    private int Parent(int i) => (i - 1) / _d;

    private int FirstChild(int i) => _d * i + 1;

    /// <summary>Floyd's construction: sift down every parent, from the last one back to the root.</summary>
    private void Heapify()
    {
        _t.Note("Heapify: sift down every parent, from the last one back to the root");
        for (int i = Parent(Size - 1); i >= 0; i--)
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
        Grow(Size);
        Size++;
        _items.Range("heap", 0, Size - 1);
        ShowSize();
        SiftUp(Size - 1);
        return true;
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
            Exchange(0, last);  // the last leaf takes the root's place
        }
        Size--;
        _items.Extent(Size, _capacity);
        _items.Range("heap", 0, Size - 1);
        Shrink(last);
        ShowSize();
        SiftDown(0);
        return smallest;
    }

    /// <summary>Let items[i] rise while it is smaller than its parent.</summary>
    private void SiftUp(int i)
    {
        while (i > 0)
        {
            int parent = Parent(i);
            if (!_items.Less(i, parent))
            {
                break;
            }
            Exchange(i, parent);
            i = parent;
        }
    }

    /// <summary>Let items[i] sink until none of its children is smaller. Finding the smallest child takes d - 1 comparisons.</summary>
    private void SiftDown(int i)
    {
        while (FirstChild(i) < Size)
        {
            int first = FirstChild(i);
            int last = Math.Min(first + _d, Size) - 1;
            _items.Range("children", first, last);
            int best = first;
            for (int child = first + 1; child <= last; child++)
            {
                if (_items.Less(child, best))
                {
                    best = child;
                }
            }
            if (!_items.Less(best, i))
            {
                break;
            }
            Exchange(i, best);
            i = best;
        }
        _items.Range("children", 1, 0);
    }

    /// <summary>Swap two slots of the array, and the two values the tree shows for them.</summary>
    private void Exchange(int i, int j)
    {
        _items.Swap(i, j);
        _shown[i].SetValue(_items.Peek(i));
        _shown[j].SetValue(_items.Peek(j));
    }

    /// <summary>Draw slot i in the tree, as the last child of its parent.</summary>
    private void Grow(int i)
    {
        TracedNode node = _tree.Create(_items.Peek(i));
        node.Note($"[{i}]");
        _shown.Add(node);
        if (i > 0)
        {
            TracedNode above = _shown[Parent(i)];
            above.SetChildren([.. above.Children(), node]);
        }
    }

    /// <summary>Take slot i, the last one, out of the tree.</summary>
    private void Shrink(int i)
    {
        TracedNode node = _shown[^1];
        _shown.RemoveAt(_shown.Count - 1);
        if (i > 0)
        {
            TracedNode above = _shown[Parent(i)];
            List<TracedNode> children = above.Children();
            children.RemoveAt(children.Count - 1);
            above.SetChildren(children);
        }
        _tree.Free(node);
    }

    /// <summary>The size, and the number of levels the tree needs for it.</summary>
    private void ShowSize()
    {
        _t.Set("size", Size);
        int levels = 0;
        int full = 0;  // how many slots the first `levels` levels hold
        int width = 1;
        while (full < Size)
        {
            full += width;
            width *= _d;
            levels++;
        }
        _t.Set("levels", levels);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int d = input.GetProperty("d").GetInt32();
        t.Set("d", d);
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var heap = new DAryHeap(t, d, input.GetProperty("capacity").GetInt32(), values);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string? name = operation[0].GetString();
            if (name == "insert")
            {
                heap.Insert(operation[1].GetInt32());
            }
            else if (name == "extract_min")
            {
                heap.ExtractMin();
            }
        }
    }
}
