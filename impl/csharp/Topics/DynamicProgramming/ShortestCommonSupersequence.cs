// Shortest common supersequence: the shortest string that contains two strings as subsequences.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class ShortestCommonSupersequence
{
    /// <summary>One label per row or column: each character, then an empty one for the empty suffix.</summary>
    private static List<string> Labels(string s) => [.. s.Select(ch => ch.ToString()), ""];

    /// <summary>
    /// Return a shortest string that has both a and b as subsequences.
    /// Characters the two share in a longest common subsequence are written once; every other
    /// character is written on its own. So the answer is len(a) + len(b) - LCS characters long.
    /// </summary>
    public static string Solve(string a, string b, Tracer t)
    {
        int n = a.Length, m = b.Length;
        // lcs[i][j]: the longest common subsequence of the suffixes a[i:] and b[j:]. The last row and
        // column stand for an empty suffix.
        TracedGrid lcs = t.Table("lcs", Labels(a), Labels(b));
        for (int r = 0; r <= n; r++)
        {
            lcs.Set(r, m, 0);
        }
        for (int c = 0; c < m; c++)
        {
            lcs.Set(n, c, 0);
        }
        for (int r = n - 1; r >= 0; r--)
        {
            for (int c = m - 1; c >= 0; c--)
            {
                if (a[r] == b[c])
                {
                    int diagonal = lcs.Get(r + 1, c + 1);
                    lcs.Set(r, c, diagonal + 1);
                }
                else
                {
                    int below = lcs.Get(r + 1, c);
                    int right = lcs.Get(r, c + 1);
                    lcs.Set(r, c, Math.Max(below, right));
                }
            }
        }
        t.Set("lcs", lcs.Value(0, 0));

        // Walk forward from the top-left corner, writing the supersequence as we go.
        TracedText first = t.Text("a", a);
        TracedText second = t.Text("b", b);
        TracedText output = t.Text("result", "");
        int i = 0, j = 0;
        while (i < n || j < m)
        {
            lcs.Mark(i, j, "path");
            if (i < n && j < m && a[i] == b[j])
            {
                output.Append(a[i].ToString()); // a shared character, written once for both
                output.Mark(output.Length - 1, "path");
                first.Mark(i, "path");
                second.Mark(j, "path");
                i++;
                j++;
            }
            else if (j == m || (i < n && lcs.Value(i + 1, j) >= lcs.Value(i, j + 1)))
            {
                output.Append(a[i].ToString()); // a[i] is not in the common part that is left: write it alone
                first.Mark(i, "visited");
                i++;
            }
            else
            {
                output.Append(b[j].ToString());
                second.Mark(j, "visited");
                j++;
            }
        }
        lcs.Mark(n, m, "path");
        t.Set("length", output.Length);
        return output.ToString();
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("a").GetString()!, input.GetProperty("b").GetString()!, t);
}
