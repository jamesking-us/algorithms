// Palindrome partitioning: cut a string into the fewest pieces that each read the same both ways.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class PalindromePartitioning
{
    /// <summary>One label per character.</summary>
    private static List<string> Labels(string s) => s.Select(ch => ch.ToString()).ToList();

    /// <summary>Return the pieces of a split of s into palindromes that uses the fewest cuts.</summary>
    public static List<string> Solve(string s, Tracer t)
    {
        int n = s.Length;
        TracedText text = t.Text("text", s);
        TracedGrid palindrome = t.Table("palindrome", Labels(s), Labels(s)); // palindrome[i][j]: 1 if s[i..j] is a palindrome
        TracedGrid cuts = t.Table("cuts", ["fewest"], Labels(s)); // cuts[j]: the fewest cuts that split s[0..j] into palindromes
        int[] start = new int[n]; // where the last piece of that best split begins

        // A substring is a palindrome when its ends match and what lies between them is one.
        for (int length = 1; length <= n; length++)
        {
            for (int i = 0; i + length <= n; i++)
            {
                int j = i + length - 1;
                if (!text.Equal(i, text, j))
                {
                    palindrome.Set(i, j, 0);
                }
                else if (length <= 2)
                {
                    palindrome.Set(i, j, 1); // nothing lies between the ends
                }
                else
                {
                    int inside = palindrome.Get(i + 1, j - 1);
                    palindrome.Set(i, j, inside);
                }
            }
        }

        // The last piece of a split of s[0..j] is some palindrome s[i..j]; before it comes a shorter prefix.
        for (int j = 0; j < n; j++)
        {
            text.Range("piece", 0, j);
            int whole = palindrome.Get(0, j);
            if (whole == 1)
            {
                cuts.Set(0, j, 0); // the whole prefix is a palindrome: no cut needed
                continue;
            }
            int best = -1;
            for (int i = 1; i <= j; i++)
            {
                text.Range("piece", i, j);
                if (palindrome.Get(i, j) == 1)
                {
                    int before = cuts.Get(0, i - 1);
                    if (best == -1 || before + 1 < best)
                    {
                        best = before + 1;
                        start[j] = i;
                    }
                }
            }
            cuts.Set(0, j, best);
        }
        text.Range("piece", 1, 0);
        var pieces = new List<string>();
        if (n == 0)
        {
            return pieces;
        }
        t.Set("fewest cuts", cuts.Value(0, n - 1));

        // Walk back: each step takes off the last piece of the best split.
        int end = n - 1;
        while (end >= 0)
        {
            int begin = start[end];
            cuts.Mark(0, end, "path");
            palindrome.Mark(begin, end, "path");
            pieces.Add(s.Substring(begin, end - begin + 1));
            end = begin - 1;
        }
        pieces.Reverse();
        t.Set("pieces", string.Join(" | ", pieces));
        return pieces;
    }

    public static void Run(JsonElement input, Tracer t) => Solve(input.GetProperty("text").GetString()!, t);
}
