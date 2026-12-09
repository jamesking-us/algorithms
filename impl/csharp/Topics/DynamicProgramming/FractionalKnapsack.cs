// Fractional knapsack: fill a knapsack with the most value when items can be cut, by taking the best value per weight first.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class FractionalKnapsack
{
    private const int Weight = 0, Value = 1, Taken = 2; // the columns of the table

    /// <summary>Items are named A, B, C, ... in input order.</summary>
    public static string Name(int k) => ((char)('A' + k)).ToString();

    /// <summary>
    /// Return (taken, total): the weight taken of each item, and the value of what was taken.
    /// Weights are positive.
    /// </summary>
    public static (int[] Taken, double Total) Pack(int[] weights, int[] values, int capacity, Tracer t)
    {
        int n = weights.Length;
        // Negative when item i is worth more per unit of weight: values[i] / weights[i] > values[j] / weights[j].
        // Multiplying both sides by the two weights compares the same thing with nothing rounded.
        var richerFirst = Comparer<int>.Create((i, j) =>
            ((long)values[j] * weights[i]).CompareTo((long)values[i] * weights[j]));
        // Best first; equal ratios stay in input order, because OrderBy is a stable sort.
        int[] order = Enumerable.Range(0, n).OrderBy(k => k, richerFirst).ToArray();
        TracedGrid table = t.Table("items", order.Select(Name).ToList(), ["w", "v", "take"]);
        for (int row = 0; row < n; row++)
        {
            table.Set(row, Weight, weights[order[row]]);
            table.Set(row, Value, values[order[row]]);
        }

        int[] taken = new int[n];
        double total = 0.0;
        int room = capacity;
        t.Set("room", room);
        for (int row = 0; row < n; row++)
        {
            int k = order[row];
            int weight = table.Get(row, Weight);
            int take = Math.Min(weight, room);
            taken[k] = take;
            table.Set(row, Taken, take);
            if (take == 0)
            {
                table.Mark(row, Taken, "rejected"); // the knapsack is already full
                continue;
            }
            table.Mark(row, Taken, "path");
            if (take < weight)
            {
                t.Note($"Item {Name(k)} does not fit whole: take {take} of its {weight}, and the same share of its value");
            }
            total += (double)values[k] * take / weight;
            room -= take;
            t.Set("room", room);
            t.Set("total value", total);
        }
        return (taken, total);
    }

    public static void Run(JsonElement input, Tracer t) =>
        Pack(Integers(input.GetProperty("weights")), Integers(input.GetProperty("values")),
            input.GetProperty("capacity").GetInt32(), t);

    private static int[] Integers(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToArray();
}
