// Partition problem: split the numbers into two groups with equal sums, by subset sum to half the total.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class PartitionProblem
{
    /// <summary>Put every value in first or second so that both add up to the same. Return false if that cannot be done.</summary>
    public static bool Partition(TracedArray values, TracedList first, TracedList second, Tracer t)
    {
        int n = values.Length;
        int total = 0;
        for (int i = 0; i < n; i++)
        {
            total += values.Get(i);
        }
        t.Set("total", total);
        if (total % 2 == 1)
        {
            t.Note($"The total {total} is odd: no two groups of whole numbers can have equal sums");
            return false;
        }
        int half = total / 2;
        t.Set("half", half);

        // reach[i][s] is 1 if some of the first i values add up to exactly s.
        var rowLabels = new List<string> { "none" };
        for (int i = 0; i < n; i++) rowLabels.Add(values.Peek(i).ToString());
        var colLabels = Enumerable.Range(0, half + 1).Select(s => s.ToString()).ToList();
        TracedGrid reach = t.Table("reach", rowLabels, colLabels);
        reach.Set(0, 0, 1); // no values add up to 0
        for (int s = 1; s <= half; s++)
        {
            reach.Set(0, s, 0);
        }
        for (int i = 1; i <= n; i++)
        {
            int value = values.Peek(i - 1);
            values.Pointer("i", i - 1);
            for (int s = 0; s <= half; s++)
            {
                int reachable = reach.Get(i - 1, s); // leave the value out
                if (reachable == 0 && value <= s)
                {
                    reachable = reach.Get(i - 1, s - value); // put the value in
                }
                reach.Set(i, s, reachable);
            }
        }
        values.Pointer("i", -1);

        if (reach.Value(n, half) == 0)
        {
            t.Note($"No group of the values adds up to {half}");
            return false;
        }

        // Walk back from the corner. Where the cell above also holds 1, the value was not needed.
        int sum = half;
        for (int i = n; i > 0; i--)
        {
            if (reach.Value(i - 1, sum) == 1)
            {
                reach.Mark(i, sum, "visited");
                values.Mark(i - 1, "visited");
                second.Append(values.Peek(i - 1));
            }
            else
            {
                reach.Mark(i, sum, "path");
                values.Mark(i - 1, "path");
                first.Append(values.Peek(i - 1));
                sum -= values.Peek(i - 1);
            }
        }
        return true;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedArray values = t.Array("values", input.GetProperty("values"));
        TracedList first = t.List("first group");
        TracedList second = t.List("second group");
        Partition(values, first, second, t);
    }
}
