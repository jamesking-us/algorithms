// A circular linked list: the last node links back to the first, so the list has no end.
using System.Text.Json;
using Algoviz;

namespace Topics.Linear;

/// <summary>A ring of nodes known by its tail. The head is the node after the tail, one step away.</summary>
public sealed class CircularLinkedList(Tracer t)
{
    public TracedNodes Nodes { get; } = t.Nodes("ring", "list");
    public TracedNode? Tail { get; private set; }
    public int Size { get; private set; }

    /// <summary>Add a value before the head: the new node goes in after the tail.</summary>
    public void PushFront(int value)
    {
        TracedNode node = Nodes.Create(value);
        if (Tail is null)
        {
            node.SetNext(node);  // one node alone links to itself
            Tail = node;
            Nodes.Pointer("tail", Tail);
        }
        else
        {
            node.SetNext(Tail.Next);
            Tail.SetNext(node);
        }
        Size++;
    }

    /// <summary>Add a value after the tail: the same two links as PushFront, and then the tail moves on to it.</summary>
    public void PushBack(int value)
    {
        PushFront(value);
        Tail = Tail!.Next;
        Nodes.Pointer("tail", Tail);
    }

    /// <summary>Make the head the tail. Nothing is relinked: only the tail moves one step.</summary>
    public void Rotate()
    {
        if (Tail is not null)
        {
            Tail = Tail.Next;
            Nodes.Pointer("tail", Tail);
        }
    }

    /// <summary>Unlink the node after <c>prev</c> and return its value.</summary>
    public int RemoveAfter(TracedNode prev)
    {
        TracedNode target = prev.Next!;
        int value = target.Value();
        if (target == prev)
        {
            Tail = null;
            Nodes.Pointer("tail", null);
        }
        else
        {
            prev.SetNext(target.Next);
            if (target == Tail)
            {
                Tail = prev;
                Nodes.Pointer("tail", Tail);
            }
        }
        Nodes.Free(target);
        Size--;
        return value;
    }

    /// <summary>Remove and return the head's value, or null if the ring is empty.</summary>
    public int? PopFront()
    {
        if (Tail is null)
        {
            return null;
        }
        return RemoveAfter(Tail);
    }

    /// <summary>The values from head to tail, untraced.</summary>
    public List<int> ToList()
    {
        var values = new List<int>();
        if (Tail is not null)
        {
            TracedNode node = Tail.Next!;
            while (true)
            {
                values.Add(node.Peek());
                if (node == Tail)
                {
                    break;
                }
                node = node.Next!;
            }
        }
        return values;
    }

    /// <summary>Count round the ring and remove every <c>step</c>-th node until one is left. Returns the survivor's value.</summary>
    public static int? Josephus(CircularLinkedList ring, int step, TracedList output)
    {
        if (ring.Tail is null)
        {
            return null;
        }
        TracedNode prev = ring.Tail;
        while (ring.Size > 1)
        {
            for (int count = 0; count < step - 1; count++)
            {
                prev = prev.Next!;
                ring.Nodes.Pointer("prev", prev);
            }
            output.Append(ring.RemoveAfter(prev));
        }
        ring.Nodes.Drop("prev");
        return ring.Tail!.Value();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var ring = new CircularLinkedList(t);
        foreach (JsonElement value in input.GetProperty("values").EnumerateArray())
        {
            ring.PushBack(value.GetInt32());
        }
        TracedList? output = null;
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            switch (operation[0].GetString())
            {
                case "push_front":
                    ring.PushFront(operation[1].GetInt32());
                    break;
                case "push_back":
                    ring.PushBack(operation[1].GetInt32());
                    break;
                case "rotate":
                    ring.Rotate();
                    break;
                case "pop_front":
                    ring.PopFront();
                    break;
                case "josephus":
                    output ??= t.List("removed");
                    int? survivor = Josephus(ring, operation[1].GetInt32(), output);
                    if (survivor is not null)
                    {
                        t.Set("survivor", survivor.Value);
                    }
                    break;
            }
        }
    }
}
