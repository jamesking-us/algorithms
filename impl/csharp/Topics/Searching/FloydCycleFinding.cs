// Floyd's cycle finding: a tortoise and a hare on a linked list that may loop back on itself.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class FloydCycleFinding
{
    /// <summary>Return the first node of the cycle and the cycle's length, or (null, 0) if the list ends.</summary>
    public static (TracedNode? Start, int Length) FindCycle(TracedNodes nodes, Tracer t, TracedNode? head)
    {
        // Phase 1: the hare takes two steps for every one the tortoise takes.
        TracedNode? tortoise = head;
        TracedNode? hare = head;
        nodes.Pointer("tortoise", tortoise);
        nodes.Pointer("hare", hare);
        int steps = 0;
        bool met = false;
        while (hare?.Next != null)
        {
            tortoise = tortoise!.Next;
            hare = hare.Next.Next;
            steps++;
            t.Set("steps", steps);
            nodes.Pointer("tortoise", tortoise);
            nodes.Pointer("hare", hare);
            if (tortoise == hare)
            {
                met = true;
                break;
            }
        }
        if (!met)
        {
            t.Note("The hare reached the end of the list: there is no cycle");
            return (null, 0);
        }
        hare!.Mark("pivot");
        t.Note("They meet inside the cycle");

        // Phase 2: from the head and from the meeting point, at the same speed, they meet at the start.
        tortoise = head;
        nodes.Pointer("tortoise", tortoise);
        while (tortoise != hare)
        {
            tortoise = tortoise!.Next;
            hare = hare!.Next;
            nodes.Pointer("tortoise", tortoise);
            nodes.Pointer("hare", hare);
        }
        TracedNode start = tortoise!;
        start.Mark("target");
        nodes.Drop("tortoise");

        // Phase 3: walk once round the cycle to measure it.
        int length = 1;
        t.Set("length", length);
        hare = start.Next;
        nodes.Pointer("hare", hare);
        while (hare != start)
        {
            hare!.Mark("path");
            length++;
            t.Set("length", length);
            hare = hare.Next;
            nodes.Pointer("hare", hare);
        }
        nodes.Drop("hare");
        return (start, length);
    }

    /// <summary>Link the values into a list; the last node links back to node cycleStart, if it is not -1.</summary>
    public static TracedNode? Build(TracedNodes nodes, IReadOnlyList<int> values, int cycleStart)
    {
        var created = new List<TracedNode>();
        foreach (int value in values)
        {
            created.Add(nodes.Create(value));
        }
        for (int i = 0; i + 1 < created.Count; i++)
        {
            created[i].SetNext(created[i + 1]);
        }
        if (created.Count == 0)
        {
            return null;
        }
        nodes.Pointer("head", created[0]);
        if (cycleStart >= 0)
        {
            created[^1].SetNext(created[cycleStart]);
        }
        return created[0];
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedNodes nodes = t.Nodes("list", "list");
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        TracedNode? head = Build(nodes, values, input.GetProperty("cycle_start").GetInt32());
        FindCycle(nodes, t, head);
    }
}
