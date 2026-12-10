// Wildcard matching: does a pattern with ? (any one character) and * (any run of characters) match the whole text?
//
// Two ways: a table of every prefix of the pattern against every prefix of the text, or one pass
// with two pointers that backs up to the last * whenever the characters disagree.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class WildcardMatching
{
    /// <summary>An empty label, then one label per character.</summary>
    private static List<string> Labels(string s) => [.. new[] { "" }.Concat(s.Select(ch => ch.ToString()))];

    /// <summary>Row i, column j of the table is 1 if the first i characters of the pattern match the first j of the text.</summary>
    public static bool MatchTable(TracedText text, TracedText pattern, Tracer t)
    {
        int n = text.Length;
        int m = pattern.Length;
        TracedGrid table = t.Table("matches", Labels(pattern.ToString()), Labels(text.ToString()));
        table.Set(0, 0, 1); // the empty pattern matches the empty text
        for (int j = 1; j <= n; j++)
        {
            table.Set(0, j, 0); // and nothing longer
        }
        for (int i = 1; i <= m; i++)
        {
            char p = pattern.Get(i - 1);
            for (int j = 0; j <= n; j++)
            {
                int value;
                if (p == '*')
                {
                    // The * matches nothing (the row above), or one more character than it did to the left.
                    int above = table.Get(i - 1, j);
                    if (above == 1)
                    {
                        value = 1;
                    }
                    else if (j > 0)
                    {
                        value = table.Get(i, j - 1);
                    }
                    else
                    {
                        value = 0;
                    }
                }
                else if (j == 0)
                {
                    value = 0; // a ? or a letter needs a character
                }
                else if (p == '?' || text.Equal(j - 1, pattern, i - 1))
                {
                    value = table.Get(i - 1, j - 1); // this character matches: the rest must match without it
                }
                else
                {
                    value = 0;
                }
                table.Set(i, j, value);
            }
        }
        bool matched = table.Value(m, n) == 1;
        if (matched)
        {
            TraceBack(table, pattern, text);
        }
        else
        {
            table.Mark(m, n, "rejected");
        }
        return matched;
    }

    /// <summary>Follow one way the pattern matches back from the corner, marking the cells it passes through.</summary>
    public static void TraceBack(TracedGrid table, TracedText pattern, TracedText text)
    {
        int i = pattern.Length;
        int j = text.Length;
        table.Mark(i, j, "path");
        while (i > 0 || j > 0)
        {
            if (i > 0 && pattern.Peek(i - 1) == '*')
            {
                if (j > 0 && table.Value(i, j - 1) == 1)
                {
                    text.Mark(j - 1, "visited"); // swallowed by the *
                    j--;
                }
                else
                {
                    i--;
                }
            }
            else
            {
                text.Mark(j - 1, "done"); // matched by a letter or a ?
                i--;
                j--;
            }
            table.Mark(i, j, "path");
        }
    }

    /// <summary>Match characters left to right. On a mismatch, let the last * swallow one more character and retry after it.</summary>
    public static bool MatchGreedy(TracedText text, TracedText pattern, Tracer t)
    {
        int n = text.Length;
        int m = pattern.Length;
        int i = 0; // the next character of the text
        int j = 0; // the next character of the pattern
        int star = -1; // where the last * seen in the pattern is, or -1
        int starFrom = 0; // where in the text that * begins
        int resume = 0; // where in the text the pattern after the * starts: the * swallowed the characters between
        while (i < n)
        {
            text.Pointer("i", i);
            pattern.Pointer("j", j);
            char p = j < m ? pattern.Get(j) : '\0';
            if (p == '*')
            {
                if (resume > starFrom)
                {
                    text.Range("star span", 0, -1); // the earlier * is settled
                }
                star = j; // try the * on nothing first
                starFrom = i;
                resume = i;
                pattern.Pointer("star", star);
                j++;
            }
            else if (p != '\0' && (p == '?' || text.Equal(i, pattern, j)))
            {
                i++;
                j++;
            }
            else if (star >= 0)
            {
                // Back up: the last * swallows one more character, and the pattern after it starts again there.
                resume++;
                text.Range("star span", starFrom, resume - 1);
                i = resume;
                j = star + 1;
            }
            else
            {
                t.Note($"Text position {i} cannot be matched and there is no * to fall back on");
                break;
            }
        }
        if (i == n)
        {
            while (j < m && pattern.Get(j) == '*')
            {
                j++; // a * left at the end matches nothing
            }
        }
        text.Pointer("i", -1);
        pattern.Pointer("j", j < m ? j : -1);
        return i == n && j == m;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        TracedText pattern = t.Text("pattern", input.GetProperty("pattern").GetString()!);
        bool matched;
        if (input.GetProperty("method").GetString() == "table")
        {
            t.Legend("visited", "Swallowed by *");
            t.Legend("done", "Matched");
            matched = MatchTable(text, pattern, t);
        }
        else
        {
            matched = MatchGreedy(text, pattern, t);
        }
        t.Set("match", matched ? "yes" : "no");
    }
}
