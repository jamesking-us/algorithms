// Needleman-Wunsch: the best global alignment of two strings under match, mismatch and gap scores.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class NeedlemanWunsch
{
    public const char Gap = '-';

    /// <summary>One label per row or column: an empty one for the empty prefix, then each character.</summary>
    private static List<string> Labels(string s) => ["", .. s.Select(ch => ch.ToString())];

    /// <summary>The score of a column that holds the characters x and y.</summary>
    private static int Pair(char x, char y, int match, int mismatch) => x == y ? match : mismatch;

    /// <summary>
    /// Line up all of a with all of b for the highest score. Return both, padded with '-' at the gaps.
    /// A column of two equal characters scores <paramref name="match"/>, two different ones
    /// <paramref name="mismatch"/>, and a character against a gap scores <paramref name="gap"/> (usually negative).
    /// </summary>
    public static (string Top, string Bottom) Align(string a, string b, int match, int mismatch, int gap, Tracer t)
    {
        int n = a.Length, m = b.Length;
        TracedGrid score = t.Table("score", Labels(a), Labels(b));
        for (int r = 0; r <= n; r++)
        {
            score.Set(r, 0, r * gap); // the first r characters of a, all against gaps
        }
        for (int c = 1; c <= m; c++)
        {
            score.Set(0, c, c * gap);
        }

        for (int r = 1; r <= n; r++)
        {
            for (int c = 1; c <= m; c++)
            {
                int column = Pair(a[r - 1], b[c - 1], match, mismatch);
                int diagonal = score.Get(r - 1, c - 1); // a[r - 1] against b[c - 1]
                int above = score.Get(r - 1, c); // a[r - 1] against a gap
                int left = score.Get(r, c - 1); // b[c - 1] against a gap
                score.Set(r, c, Math.Max(diagonal + column, Math.Max(above + gap, left + gap)));
            }
        }
        t.Set("score", score.Value(n, m));

        // Walk back from the corner, each time to a neighbour the score came from.
        var top = new StringBuilder();
        var bottom = new StringBuilder();
        int i = n, j = m;
        score.Mark(i, j, "path");
        while (i > 0 || j > 0)
        {
            int here = score.Value(i, j);
            if (i > 0 && j > 0 && here == score.Value(i - 1, j - 1) + Pair(a[i - 1], b[j - 1], match, mismatch))
            {
                top.Insert(0, a[i - 1]);
                bottom.Insert(0, b[j - 1]);
                i--;
                j--;
            }
            else if (i > 0 && here == score.Value(i - 1, j) + gap)
            {
                top.Insert(0, a[i - 1]);
                bottom.Insert(0, Gap);
                i--;
            }
            else
            {
                top.Insert(0, Gap);
                bottom.Insert(0, b[j - 1]);
                j--;
            }
            score.Mark(i, j, "path");
        }

        // Show the alignment, one string above the other.
        TracedText upper = t.Text("aligned a", top.ToString());
        TracedText lower = t.Text("aligned b", bottom.ToString());
        lower.Align(upper, 0);
        for (int k = 0; k < top.Length; k++)
        {
            if (top[k] == bottom[k])
            {
                upper.Mark(k, "done");
                lower.Mark(k, "done");
            }
            else if (top[k] != Gap && bottom[k] != Gap)
            {
                upper.Mark(k, "rejected");
                lower.Mark(k, "rejected");
            }
        }
        return (top.ToString(), bottom.ToString());
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Match");
        t.Legend("rejected", "Mismatch");
        Align(input.GetProperty("a").GetString()!, input.GetProperty("b").GetString()!,
            input.GetProperty("match").GetInt32(), input.GetProperty("mismatch").GetInt32(),
            input.GetProperty("gap").GetInt32(), t);
    }
}
