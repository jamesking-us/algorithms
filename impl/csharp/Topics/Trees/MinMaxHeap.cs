// A min-max heap: a binary heap whose levels alternate between min and max, so that both the smallest and the largest value are at hand.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A min-max heap of integers with a fixed capacity, stored as a binary heap is.
/// Every value on a min level (depth 0, 2, 4...) is the smallest in its subtree; every value
/// on a max level (depth 1, 3, 5...) is the largest in its subtree. So the smallest value is
/// the root and the largest is one of the root's two children.
/// </summary>
public sealed class MinMaxHeap
{
    private readonly Tracer _t;
    private readonly int _capacity;
    private readonly TracedArray _items;
    private int _size;

    public MinMaxHeap(Tracer t, int capacity)
    {
        _t = t;
        _capacity = capacity;
        _items = t.Array("items", new int[capacity], "heap");
        _items.Range("heap", 0, -1);
        _t.Set("size", 0);
    }

    /// <summary>Whether items[i] is on a min level: the root's level, then every second level below it.</summary>
    public static bool IsMinLevel(int i)
    {
        int level = 0;
        while (i > 0)
        {
            i = (i - 1) / 2;
            level++;
        }
        return level % 2 == 0;
    }

    /// <summary>Add a value in the next free slot and let it rise among the min or the max levels. Refused when full.</summary>
    public bool Insert(int value)
    {
        if (_size == _capacity)
        {
            _t.Note("The heap is full: insert refused");
            return false;
        }
        int i = _size;
        _items.Set(i, value);
        _size++;
        _items.Range("heap", 0, _size - 1);
        _t.Set("size", _size);
        PushUp(i);
        return true;
    }

    /// <summary>Compare the new value with its parent once to learn which kind of level it belongs to, then climb by grandparents.</summary>
    private void PushUp(int i)
    {
        if (i == 0)
        {
            return;
        }
        int parent = (i - 1) / 2;
        if (IsMinLevel(i))
        {
            if (_items.Less(parent, i))
            {
                _t.Note("Larger than its parent, a max node: swap, then climb the max levels by grandparents");
                _items.Swap(i, parent);
                PushUpMax(parent);
            }
            else
            {
                _t.Note("Not larger than its parent, a max node: climb the min levels by grandparents");
                PushUpMin(i);
            }
        }
        else
        {
            if (_items.Less(i, parent))
            {
                _t.Note("Smaller than its parent, a min node: swap, then climb the min levels by grandparents");
                _items.Swap(i, parent);
                PushUpMin(parent);
            }
            else
            {
                _t.Note("Not smaller than its parent, a min node: climb the max levels by grandparents");
                PushUpMax(i);
            }
        }
    }

    /// <summary>Rise two levels at a time while smaller than the grandparent.</summary>
    private void PushUpMin(int i)
    {
        while (i > 2)
        {
            int grandparent = ((i - 1) / 2 - 1) / 2;
            if (!_items.Less(i, grandparent))
            {
                break;
            }
            _items.Swap(i, grandparent);
            i = grandparent;
        }
    }

    /// <summary>Rise two levels at a time while larger than the grandparent.</summary>
    private void PushUpMax(int i)
    {
        while (i > 2)
        {
            int grandparent = ((i - 1) / 2 - 1) / 2;
            if (!_items.Less(grandparent, i))
            {
                break;
            }
            _items.Swap(i, grandparent);
            i = grandparent;
        }
    }

    /// <summary>Remove and return the smallest value, the root; null if the heap is empty.</summary>
    public int? DeleteMin()
    {
        if (_size == 0)
        {
            _t.Note("The heap is empty: delete_min refused");
            return null;
        }
        _t.Note("The smallest value is the root");
        return RemoveAt(0, "min");
    }

    /// <summary>Remove and return the largest value, the larger child of the root; null if the heap is empty.</summary>
    public int? DeleteMax()
    {
        if (_size == 0)
        {
            _t.Note("The heap is empty: delete_max refused");
            return null;
        }
        int at = 0;
        if (_size == 2)
        {
            at = 1;
        }
        else if (_size > 2)
        {
            at = _items.Less(1, 2) ? 2 : 1;
        }
        _t.Note(at > 0 ? "The largest value is the larger child of the root" : "One value: it is the largest too");
        return RemoveAt(at, "max");
    }

    /// <summary>Take items[at] out: the last leaf takes its place and sinks.</summary>
    private int RemoveAt(int at, string which)
    {
        _items.Mark(at, "target");
        int removed = _items.Get(at);
        _t.Set(which, removed);
        int last = _size - 1;
        if (at != last)
        {
            _items.Swap(at, last); // the last leaf takes the removed value's place
        }
        _size--;
        _items.Range("heap", 0, _size - 1);
        _items.Set(last, 0);
        _items.Mark(at, "idle");
        _t.Set("size", _size);
        if (at < _size)
        {
            PushDown(at);
        }
        return removed;
    }

    private void PushDown(int i)
    {
        if (IsMinLevel(i))
        {
            PushDownMin(i);
        }
        else
        {
            PushDownMax(i);
        }
    }

    /// <summary>Sink on the min levels: swap with the smallest child or grandchild while it is smaller.</summary>
    private void PushDownMin(int i)
    {
        while (2 * i + 1 < _size)
        {
            int m = ExtremeBelow(i, smallest: true);
            if (m > 2 * i + 2) // a grandchild
            {
                if (!_items.Less(m, i))
                {
                    break;
                }
                _items.Swap(m, i);
                int parent = (m - 1) / 2;
                if (_items.Less(parent, m)) // it may now be larger than the max level between them
                {
                    _items.Swap(m, parent);
                }
                i = m;
            }
            else // a child, on a max level: the value has no grandchildren to pass
            {
                if (_items.Less(m, i))
                {
                    _items.Swap(m, i);
                }
                break;
            }
        }
    }

    /// <summary>Sink on the max levels: swap with the largest child or grandchild while it is larger.</summary>
    private void PushDownMax(int i)
    {
        while (2 * i + 1 < _size)
        {
            int m = ExtremeBelow(i, smallest: false);
            if (m > 2 * i + 2) // a grandchild
            {
                if (!_items.Less(i, m))
                {
                    break;
                }
                _items.Swap(m, i);
                int parent = (m - 1) / 2;
                if (_items.Less(m, parent)) // it may now be smaller than the min level between them
                {
                    _items.Swap(m, parent);
                }
                i = m;
            }
            else // a child, on a min level
            {
                if (_items.Less(i, m))
                {
                    _items.Swap(m, i);
                }
                break;
            }
        }
    }

    /// <summary>The index of the smallest (or largest) of the children and grandchildren of items[i].</summary>
    private int ExtremeBelow(int i, bool smallest)
    {
        int firstChild = 2 * i + 1;
        int[] candidates = [firstChild + 1, 2 * firstChild + 1, 2 * firstChild + 2, 2 * firstChild + 3, 2 * firstChild + 4];
        int best = firstChild;
        foreach (int c in candidates)
        {
            if (c >= _size)
            {
                break;
            }
            if (smallest ? _items.Less(c, best) : _items.Less(best, c))
            {
                best = c;
            }
        }
        return best;
    }

    /// <summary>The values in array order, untraced.</summary>
    public int[] ToArray() => _items.ToArray()[.._size];

    private static void Apply(MinMaxHeap heap, JsonElement operation)
    {
        string name = operation[0].GetString()!;
        switch (name)
        {
            case "insert":
                heap.Insert(operation[1].GetInt32());
                break;
            case "delete_min":
                heap.DeleteMin();
                break;
            case "delete_max":
                heap.DeleteMax();
                break;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var heap = new MinMaxHeap(t, input.GetProperty("capacity").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            Apply(heap, operation);
        }
    }
}
