// 0/1 knapsack: the most valuable set of items that fits, where each item is taken or left.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class Knapsack01
{
    /// <summary>Return the indices of a most valuable set of items whose total weight fits in capacity.</summary>
    public static List<int> Solve(int[] weights, int[] values, int capacity, Tracer t)
    {
        int n = weights.Length;
        var rowLabels = new List<string> { "none" };
        for (int k = 0; k < n; k++)
        {
            rowLabels.Add($"w{weights[k]} v{values[k]}");
        }
        var colLabels = new List<string>();
        for (int c = 0; c <= capacity; c++)
        {
            colLabels.Add(c.ToString());
        }
        TracedGrid dp = t.Table("dp", rowLabels, colLabels);
        for (int c = 0; c <= capacity; c++)
        {
            dp.Set(0, c, 0); // with no items to choose from, the knapsack is worth nothing
        }

        for (int i = 1; i <= n; i++)
        {
            int weight = weights[i - 1];
            int value = values[i - 1];
            for (int c = 0; c <= capacity; c++)
            {
                int skip = dp.Get(i - 1, c);
                if (weight > c)
                {
                    dp.Set(i, c, skip); // the item does not fit
                }
                else
                {
                    int rest = dp.Get(i - 1, c - weight);
                    dp.Set(i, c, Math.Max(skip, rest + value));
                }
            }
        }
        t.Set("best value", dp.Value(n, capacity));

        // Walk back from the corner: a value that differs from the one above means the item was taken.
        var taken = new List<int>();
        int room = capacity;
        for (int i = n; i > 0; i--)
        {
            if (dp.Value(i, room) != dp.Value(i - 1, room))
            {
                dp.Mark(i, room, "path");
                taken.Add(i - 1);
                room -= weights[i - 1];
            }
            else
            {
                dp.Mark(i, room, "visited");
            }
        }
        taken.Reverse();
        return taken;
    }

    private static int[] Integers(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToArray();

    public static void Run(JsonElement input, Tracer t) =>
        Solve(Integers(input.GetProperty("weights")), Integers(input.GetProperty("values")),
            input.GetProperty("capacity").GetInt32(), t);
}
