// Longest palindromic subsequence: fill a table of answers for every substring, shortest first.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class LongestPalindromicSubsequence
{
    /// <summary>One label per character.</summary>
    private static List<string> Labels(string s) => s.Select(ch => ch.ToString()).ToList();

    /// <summary>Return a longest subsequence of s that reads the same forwards and backwards.</summary>
    public static string Solve(string s, Tracer t)
    {
        int n = s.Length;
        TracedText text = t.Text("text", s);
        TracedGrid dp = t.Table("dp", Labels(s), Labels(s)); // dp[i][j]: the longest palindromic subsequence of s[i..j]
        for (int i = 0; i < n; i++)
        {
            dp.Set(i, i, 1); // one character is a palindrome on its own
        }

        for (int length = 2; length <= n; length++)
        {
            t.Set("length", length);
            for (int i = 0; i + length <= n; i++)
            {
                int j = i + length - 1;
                text.Range("window", i, j);
                if (text.Equal(i, text, j))
                {
                    if (length == 2)
                    {
                        dp.Set(i, j, 2); // two equal characters with nothing between them
                    }
                    else
                    {
                        int inside = dp.Get(i + 1, j - 1);
                        dp.Set(i, j, inside + 2); // the two ends wrap the best palindrome inside
                    }
                }
                else
                {
                    int below = dp.Get(i + 1, j); // leave out the first character
                    int left = dp.Get(i, j - 1); // leave out the last character
                    dp.Set(i, j, Math.Max(below, left));
                }
            }
        }
        text.Range("window", 1, 0);
        if (n == 0)
        {
            return "";
        }
        t.Set("longest", dp.Value(0, n - 1));

        // Walk back from the top right corner: matching ends are kept, other characters dropped.
        var front = new StringBuilder();
        string middle = "";
        int lo = 0;
        int hi = n - 1;
        while (lo <= hi)
        {
            if (lo == hi)
            {
                dp.Mark(lo, hi, "path");
                text.Mark(lo, "path");
                middle = s[lo].ToString();
                break;
            }
            if (s[lo] == s[hi])
            {
                dp.Mark(lo, hi, "path");
                text.Mark(lo, "path");
                text.Mark(hi, "path");
                front.Append(s[lo]);
                lo++;
                hi--;
            }
            else if (dp.Value(lo + 1, hi) >= dp.Value(lo, hi - 1))
            {
                dp.Mark(lo, hi, "visited");
                text.Mark(lo, "rejected");
                lo++;
            }
            else
            {
                dp.Mark(lo, hi, "visited");
                text.Mark(hi, "rejected");
                hi--;
            }
        }
        string half = front.ToString();
        string answer = half + middle + new string(half.Reverse().ToArray());
        t.Set("answer", answer);
        return answer;
    }

    public static void Run(JsonElement input, Tracer t) => Solve(input.GetProperty("text").GetString()!, t);
}
