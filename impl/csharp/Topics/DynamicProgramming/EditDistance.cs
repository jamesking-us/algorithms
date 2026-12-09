// Edit distance (Levenshtein): the fewest single-character edits that turn one string into another.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class EditDistance
{
    public const char Gap = '-';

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

    /// <summary>
    /// Line a up with b using the fewest edits. Return both strings, padded with '-' at the gaps.
    /// A column holding two equal characters is a match and costs nothing. Two different
    /// characters are a replacement, a gap under a character is a deletion, and a gap above a
    /// character is an insertion.
    /// </summary>
    public static (string Top, string Bottom) Solve(string a, string b, Tracer t)
    {
        TracedGrid dp = t.Table("dp", Labels(a), Labels(b));
        for (int r = 0; r <= a.Length; r++)
        {
            dp.Set(r, 0, r); // delete all r characters
        }
        for (int c = 1; c <= b.Length; c++)
        {
            dp.Set(0, c, c); // insert all c characters
        }

        for (int r = 1; r <= a.Length; r++)
        {
            for (int c = 1; c <= b.Length; c++)
            {
                if (a[r - 1] == b[c - 1])
                {
                    int diagonal = dp.Get(r - 1, c - 1);
                    dp.Set(r, c, diagonal); // the characters match: no edit
                }
                else
                {
                    int diagonal = dp.Get(r - 1, c - 1); // replace
                    int above = dp.Get(r - 1, c); // delete
                    int left = dp.Get(r, c - 1); // insert
                    dp.Set(r, c, 1 + Math.Min(diagonal, Math.Min(above, left)));
                }
            }
        }
        t.Set("distance", dp.Value(a.Length, b.Length));

        // Walk back from the corner. Each step that costs an edit is on the path.
        var top = new StringBuilder();
        var bottom = new StringBuilder();
        int i = a.Length;
        int j = b.Length;
        while (i > 0 || j > 0)
        {
            if (i > 0 && j > 0 && a[i - 1] == b[j - 1])
            {
                dp.Mark(i, j, "visited"); // match: keep the character
                top.Insert(0, a[i - 1]);
                bottom.Insert(0, b[j - 1]);
                i--;
                j--;
            }
            else if (i > 0 && j > 0 && dp.Value(i, j) == dp.Value(i - 1, j - 1) + 1)
            {
                dp.Mark(i, j, "path"); // replace a[i - 1] with b[j - 1]
                top.Insert(0, a[i - 1]);
                bottom.Insert(0, b[j - 1]);
                i--;
                j--;
            }
            else if (i > 0 && dp.Value(i, j) == dp.Value(i - 1, j) + 1)
            {
                dp.Mark(i, j, "path"); // delete a[i - 1]
                top.Insert(0, a[i - 1]);
                bottom.Insert(0, Gap);
                i--;
            }
            else
            {
                dp.Mark(i, j, "path"); // insert b[j - 1]
                top.Insert(0, Gap);
                bottom.Insert(0, b[j - 1]);
                j--;
            }
        }
        return (top.ToString(), bottom.ToString());
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("a").GetString()!, input.GetProperty("b").GetString()!, t);
}
