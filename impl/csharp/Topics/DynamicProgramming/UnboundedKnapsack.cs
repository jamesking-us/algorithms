// Unbounded knapsack: the most valuable load that fits, when every item can be taken as often as you like.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class UnboundedKnapsack
{
    /// <summary>Return the items, by index and with repeats, of a most valuable load whose total weight fits in capacity.</summary>
    public static List<int> Solve(TracedArray weights, TracedArray values, int capacity, Tracer t)
    {
        int n = weights.Length;
        TracedArray best = t.Array("best", new int[capacity + 1]); // best[c]: the most value that fits in capacity c

        for (int c = 1; c <= capacity; c++)
        {
            best.Pointer("capacity", c);
            int top = 0; // leave the knapsack empty
            for (int k = 0; k < n; k++)
            {
                int weight = weights.Get(k);
                if (weight <= c)
                {
                    int rest = best.Get(c - weight); // fill what is left after one copy of item k
                    int value = values.Get(k);
                    if (rest + value > top)
                    {
                        top = rest + value;
                    }
                }
            }
            best.Set(c, top);
        }
        best.Pointer("capacity", -1);
        t.Set("best value", best.Peek(capacity));

        // Walk back: at each capacity find an item whose copy, added to the best for what remains, gives the best.
        var taken = new List<int>();
        int room = capacity;
        while (room > 0)
        {
            int found = -1;
            for (int k = 0; k < n; k++)
            {
                int weight = weights.Peek(k);
                if (weight <= room && best.Peek(room - weight) + values.Peek(k) == best.Peek(room))
                {
                    found = k;
                    break;
                }
            }
            if (found == -1)
            {
                break; // nothing fits in what is left
            }
            best.Mark(room, "path");
            weights.Mark(found, "path");
            values.Mark(found, "path");
            taken.Add(found);
            room -= weights.Peek(found);
        }
        if (room > 0)
        {
            t.Set("left empty", room);
        }
        t.Set("items", string.Join(", ", taken));
        return taken;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedArray weights = t.Array("weights", input.GetProperty("weights"));
        TracedArray values = t.Array("values", input.GetProperty("values"));
        Solve(weights, values, input.GetProperty("capacity").GetInt32(), t);
    }
}
