// Longest common subsequence: fill a table of answers for every pair of prefixes.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class LongestCommonSubsequence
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

    /// <summary>Return a longest string that is a subsequence of both a and b.</summary>
    public static string Solve(string a, string b, Tracer t)
    {
        TracedGrid dp = t.Table("dp", Labels(a), Labels(b));
        for (int r = 0; r <= a.Length; r++)
        {
            dp.Set(r, 0, 0); // an empty prefix shares nothing
        }
        for (int c = 1; c <= b.Length; c++)
        {
            dp.Set(0, c, 0);
        }

        for (int r = 1; r <= a.Length; r++)
        {
            for (int c = 1; c <= b.Length; c++)
            {
                if (a[r - 1] == b[c - 1])
                {
                    int diagonal = dp.Get(r - 1, c - 1);
                    dp.Set(r, c, diagonal + 1);
                }
                else
                {
                    int above = dp.Get(r - 1, c);
                    int left = dp.Get(r, c - 1);
                    dp.Set(r, c, Math.Max(above, left));
                }
            }
        }

        // Walk back from the corner to read off one answer.
        var result = new StringBuilder();
        int i = a.Length;
        int j = b.Length;
        while (i > 0 && j > 0)
        {
            if (a[i - 1] == b[j - 1])
            {
                dp.Mark(i, j, "path");
                result.Insert(0, a[i - 1]);
                i--;
                j--;
            }
            else if (dp.Value(i - 1, j) >= dp.Value(i, j - 1))
            {
                dp.Mark(i, j, "visited");
                i--;
            }
            else
            {
                dp.Mark(i, j, "visited");
                j--;
            }
        }
        string answer = result.ToString();
        t.Set("answer", answer);
        return answer;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("a").GetString()!, input.GetProperty("b").GetString()!, t);
}
