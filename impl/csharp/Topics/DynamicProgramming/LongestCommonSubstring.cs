// Longest common substring: the longest run of characters that appears, unbroken, in both strings.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class LongestCommonSubstring
{
    /// <summary>One label per row or column: an empty one for the empty prefix, then each character.</summary>
    private static List<string> Labels(string s)
    {
        var labels = new List<string> { "" };
        foreach (char ch in s)
        {
            labels.Add(ch.ToString());
        }
        return labels;
    }

    /// <summary>Return a longest string that is a substring of both a and b; the first found if several tie.</summary>
    public static string Solve(string a, string b, Tracer t)
    {
        TracedGrid dp = t.Table("dp", Labels(a), Labels(b)); // dp[i][j]: the longest common run ending at a[i-1] and b[j-1]
        for (int i = 0; i <= a.Length; i++)
        {
            dp.Set(i, 0, 0); // an empty prefix ends no run
        }
        for (int j = 1; j <= b.Length; j++)
        {
            dp.Set(0, j, 0);
        }

        int best = 0, bestI = 0, bestJ = 0;
        for (int i = 1; i <= a.Length; i++)
        {
            for (int j = 1; j <= b.Length; j++)
            {
                if (a[i - 1] == b[j - 1])
                {
                    int diagonal = dp.Get(i - 1, j - 1);
                    dp.Set(i, j, diagonal + 1); // the run ending one step back grows by this character
                    if (diagonal + 1 > best)
                    {
                        if (best > 0)
                        {
                            dp.Mark(bestI, bestJ, "idle");
                        }
                        (best, bestI, bestJ) = (diagonal + 1, i, j);
                        dp.Mark(i, j, "target");
                        t.Set("longest", best);
                    }
                }
                else
                {
                    dp.Set(i, j, 0); // a mismatch breaks every run here
                }
            }
        }

        if (best == 0)
        {
            t.Note("The strings share no character, so the longest common substring is empty");
        }
        // The run is the diagonal that ends at the best cell.
        for (int k = 0; k < best; k++)
        {
            dp.Mark(bestI - k, bestJ - k, "path");
        }
        string answer = a.Substring(bestI - best, best);
        t.Set("answer", answer);
        return answer;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("a").GetString()!, input.GetProperty("b").GetString()!, t);
}
