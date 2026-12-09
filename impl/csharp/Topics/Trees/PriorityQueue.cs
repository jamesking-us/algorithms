// A priority queue: items wait with a priority, and the one whose priority comes first is the next out.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Items, numbered from 0, each waiting with a priority, on a binary heap of fixed capacity.
/// Slot i of the heap holds priority[i] and, beside it, the item it belongs to, itemAt[i].
/// position[item] is the slot an item is in, or -1: it is what lets ChangePriority find an item.
/// </summary>
public sealed class PriorityQueue
{
    private readonly Tracer _t;
    private readonly int _capacity;
    private readonly bool _highestFirst;
    private readonly TracedArray _priority;
    private readonly int[] _itemAt;
    private readonly TracedArray _position;

    /// <summary>
    /// An empty queue for items 0..itemLimit-1. The highest priority is served first, or the lowest.
    /// </summary>
    public PriorityQueue(Tracer t, int capacity, bool highestFirst, int itemLimit)
    {
        _t = t;
        _capacity = capacity;
        _highestFirst = highestFirst;
        _priority = t.Array("priority", new int[capacity], "heap");
        _itemAt = new int[capacity];
        _position = t.Array("position", Enumerable.Repeat(-1, itemLimit));
        _priority.Range("heap", 0, -1);
        _t.Set("size", Size);
    }

    public int Size { get; private set; }

    /// <summary>Add an item that is not in the queue. Refused when the queue is full.</summary>
    public bool Push(int item, int priority)
    {
        if (Size == _capacity)
        {
            _t.Note("The queue is full: push refused");
            return false;
        }
        int slot = Size;
        _priority.Set(slot, priority);
        _itemAt[slot] = item;
        _position.Set(item, slot);
        Size++;
        _priority.Range("heap", 0, Size - 1);
        _t.Set("size", Size);
        SiftUp(slot);
        return true;
    }

    /// <summary>The item that would be served next and its priority, or null if the queue is empty.</summary>
    public (int Item, int Priority)? Peek()
    {
        if (Size == 0)
        {
            _t.Note("The queue is empty: nothing to peek at");
            return null;
        }
        (int item, int priority) = (_itemAt[0], _priority.Get(0));
        _t.Set("first", $"item {item}, priority {priority}");
        return (item, priority);
    }

    /// <summary>
    /// Remove and return the item that is served next and its priority, or null if the queue is empty.
    /// </summary>
    public (int Item, int Priority)? Pop()
    {
        if (Size == 0)
        {
            _t.Note("The queue is empty: pop refused");
            return null;
        }
        (int item, int priority) = (_itemAt[0], _priority.Get(0));
        _t.Set("popped", $"item {item}, priority {priority}");
        int last = Size - 1;
        if (last > 0)
        {
            Swap(0, last); // the last leaf takes the root's place
        }
        Size--;
        _priority.Range("heap", 0, Size - 1);
        _priority.Set(last, 0);
        _position.Set(item, -1);
        _t.Set("size", Size);
        SiftDown(0);
        return (item, priority);
    }

    /// <summary>Give a waiting item a new priority and move it to where it now belongs.</summary>
    public bool ChangePriority(int item, int priority)
    {
        int slot = 0 <= item && item < _position.Length ? _position.Get(item) : -1;
        if (slot == -1)
        {
            _t.Note($"Item {item} is not in the queue: nothing changes");
            return false;
        }
        int old = _priority.Get(slot);
        _priority.Set(slot, priority);
        if ((priority > old) == _highestFirst)
        {
            SiftUp(slot); // it is now served sooner than before
        }
        else
        {
            SiftDown(slot);
        }
        return true;
    }

    /// <summary>Is the priority in slot i served before the one in slot j?</summary>
    private bool Before(int i, int j)
    {
        if (_highestFirst)
        {
            return _priority.Less(j, i);
        }
        return _priority.Less(i, j);
    }

    /// <summary>
    /// Exchange two slots: the priorities, the items beside them, and the items' recorded positions.
    /// </summary>
    private void Swap(int i, int j)
    {
        _priority.Swap(i, j);
        (_itemAt[i], _itemAt[j]) = (_itemAt[j], _itemAt[i]);
        _position.Set(_itemAt[i], i);
        _position.Set(_itemAt[j], j);
    }

    /// <summary>Let slot i rise while it is served before its parent.</summary>
    private void SiftUp(int i)
    {
        while (i > 0)
        {
            int parent = (i - 1) / 2;
            if (!Before(i, parent))
            {
                break;
            }
            Swap(i, parent);
            i = parent;
        }
    }

    /// <summary>Let slot i sink until neither child is served before it.</summary>
    private void SiftDown(int i)
    {
        while (2 * i + 1 < Size)
        {
            int child = 2 * i + 1;
            if (child + 1 < Size && Before(child + 1, child))
            {
                child++; // the child that is served first
            }
            if (!Before(child, i))
            {
                break;
            }
            Swap(i, child);
            i = child;
        }
    }

    /// <summary>The waiting (item, priority) pairs in heap order, untraced.</summary>
    public List<(int Item, int Priority)> ToList()
    {
        int[] priorities = _priority.ToArray();
        return Enumerable.Range(0, Size).Select(slot => (_itemAt[slot], priorities[slot])).ToList();
    }

    /// <summary>
    /// Merge sorted lists into one: keep the head of every list in a queue and always take the smallest.
    /// </summary>
    public static int[] MergeSorted(int[][] lists, Tracer t)
    {
        var starts = new int[lists.Length]; // where each list begins in the row that shows them end to end
        var row = new List<int>();
        for (int k = 0; k < lists.Length; k++)
        {
            starts[k] = row.Count;
            row.AddRange(lists[k]);
        }
        TracedArray source = t.Array("lists", row);
        for (int k = 0; k < lists.Length; k++)
        {
            if (lists[k].Length > 0)
            {
                source.Range($"list {k}", starts[k], starts[k] + lists[k].Length - 1);
            }
        }
        var queue = new PriorityQueue(t, lists.Length, highestFirst: false, itemLimit: lists.Length);
        TracedList merged = t.List("merged");
        var taken = new int[lists.Length]; // how many values have been taken from each list
        for (int k = 0; k < lists.Length; k++)
        {
            if (lists[k].Length > 0)
            {
                int head = source.Get(starts[k]);
                source.Mark(starts[k], "active");
                queue.Push(k, head);
            }
        }
        while (queue.Size > 0)
        {
            (int k, int value) = queue.Pop()!.Value;
            int at = starts[k] + taken[k]; // where the value just taken sits in the row
            source.Mark(at, "path");
            merged.Append(value);
            taken[k]++;
            if (taken[k] < lists[k].Length)
            {
                int head = source.Get(at + 1); // the next head of the same list
                source.Mark(at + 1, "active");
                queue.Push(k, head);
            }
        }
        return merged.ToArray();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        if (input.TryGetProperty("lists", out JsonElement lists))
        {
            MergeSorted(lists.EnumerateArray().Select(l => l.EnumerateArray().Select(v => v.GetInt32()).ToArray()).ToArray(), t);
            return;
        }
        JsonElement operations = input.GetProperty("operations");
        int pushes = operations.EnumerateArray().Count(operation => operation[0].GetString() == "push");
        bool highestFirst = input.GetProperty("first").GetString() == "highest";
        var queue = new PriorityQueue(t, input.GetProperty("capacity").GetInt32(), highestFirst, itemLimit: pushes);
        int nextItem = 0; // each push gets the next item number, like a ticket
        foreach (JsonElement operation in operations.EnumerateArray())
        {
            switch (operation[0].GetString())
            {
                case "push":
                    queue.Push(nextItem, operation[1].GetInt32());
                    nextItem++;
                    break;
                case "pop":
                    queue.Pop();
                    break;
                case "peek":
                    queue.Peek();
                    break;
                case "change_priority":
                    queue.ChangePriority(operation[1].GetInt32(), operation[2].GetInt32());
                    break;
            }
        }
    }
}
