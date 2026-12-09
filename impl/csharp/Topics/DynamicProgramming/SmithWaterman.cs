// Smith-Waterman: the best local alignment, the pair of stretches of two strings that line up best.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class SmithWaterman
{
    public const char Gap = '-';

    /// <summary>One label per row or column: an empty one for the empty prefix, then each character.</summary>
    private static List<string> Labels(string s) => ["", .. s.Select(ch => ch.ToString())];

    /// <summary>The score of a column that holds the characters x and y.</summary>
    private static int Pair(char x, char y, int match, int mismatch) => x == y ? match : mismatch;

    /// <summary>
    /// Find a stretch of a and a stretch of b that line up for the highest score. Return both,
    /// padded with '-' at the gaps; both are empty if no column scores above zero.
    /// A column of two equal characters scores <paramref name="match"/> (positive), two different ones
    /// <paramref name="mismatch"/>, and a character against a gap scores <paramref name="gap"/> (both negative).
    /// </summary>
    public static (string Top, string Bottom) Align(string a, string b, int match, int mismatch, int gap, Tracer t)
    {
        int n = a.Length, m = b.Length;
        TracedGrid score = t.Table("score", Labels(a), Labels(b));
        for (int r = 0; r <= n; r++)
        {
            score.Set(r, 0, 0); // an alignment may start anywhere, so nothing comes before it
        }
        for (int c = 1; c <= m; c++)
        {
            score.Set(0, c, 0);
        }

        int best = 0, bestRow = 0, bestCol = 0;
        t.Set("best", best); // an empty alignment scores zero
        for (int r = 1; r <= n; r++)
        {
            for (int c = 1; c <= m; c++)
            {
                int column = Pair(a[r - 1], b[c - 1], match, mismatch);
                int diagonal = score.Get(r - 1, c - 1);
                int above = score.Get(r - 1, c);
                int left = score.Get(r, c - 1);
                // 0: start afresh after this cell
                int value = Math.Max(Math.Max(0, diagonal + column), Math.Max(above + gap, left + gap));
                score.Set(r, c, value);
                if (value > best)
                {
                    if (best > 0)
                    {
                        score.Mark(bestRow, bestCol, "idle");
                    }
                    (best, bestRow, bestCol) = (value, r, c);
                    score.Mark(r, c, "target");
                    t.Set("best", best);
                }
            }
        }

        // Walk back from the best cell until the score falls to zero: that is where the alignment starts.
        var top = new StringBuilder();
        var bottom = new StringBuilder();
        int i = bestRow, j = bestCol;
        while (score.Value(i, j) > 0)
        {
            score.Mark(i, j, "path");
            int here = score.Value(i, j);
            if (here == score.Value(i - 1, j - 1) + Pair(a[i - 1], b[j - 1], match, mismatch))
            {
                top.Insert(0, a[i - 1]);
                bottom.Insert(0, b[j - 1]);
                i--;
                j--;
            }
            else if (here == score.Value(i - 1, j) + gap)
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
        }

        // Show the alignment, one stretch above the other.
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
