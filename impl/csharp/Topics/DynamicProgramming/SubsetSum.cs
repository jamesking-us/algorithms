// Subset sum: can some of the numbers be chosen so that they add up to the target?
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class SubsetSum
{
    /// <summary>Return the indices of values that add up to target, or null if no subset does.</summary>
    public static List<int>? Solve(int[] values, int target, Tracer t)
    {
        int n = values.Length;
        var rowLabels = new List<string> { "none" };
        foreach (int v in values)
        {
            rowLabels.Add(v.ToString());
        }
        var colLabels = new List<string>();
        for (int s = 0; s <= target; s++)
        {
            colLabels.Add(s.ToString());
        }
        TracedGrid dp = t.Table("dp", rowLabels, colLabels);
        dp.Set(0, 0, 1); // choosing nothing adds up to 0
        for (int s = 1; s <= target; s++)
        {
            dp.Set(0, s, 0);
        }

        for (int i = 1; i <= n; i++)
        {
            int value = values[i - 1];
            for (int s = 0; s <= target; s++)
            {
                int reachable = dp.Get(i - 1, s); // without this number
                if (reachable == 0 && value <= s)
                {
                    reachable = dp.Get(i - 1, s - value); // with this number
                }
                dp.Set(i, s, reachable);
            }
        }

        if (dp.Value(n, target) == 0)
        {
            t.Note("No subset adds up to the target");
            return null;
        }

        // Walk back from the corner: a number is needed only where the cell above holds 0.
        var chosen = new List<int>();
        int sum = target;
        for (int i = n; i > 0; i--)
        {
            if (dp.Value(i - 1, sum) == 1)
            {
                dp.Mark(i, sum, "visited");
            }
            else
            {
                dp.Mark(i, sum, "path");
                chosen.Add(i - 1);
                sum -= values[i - 1];
            }
        }
        chosen.Reverse();
        return chosen;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray(),
            input.GetProperty("target").GetInt32(), t);
}
