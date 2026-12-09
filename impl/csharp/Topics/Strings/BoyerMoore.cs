// Boyer-Moore: compare from the pattern's right end, then slide by the larger of two rules, bad character and good suffix.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class BoyerMoore
{
    /// <summary>The rows of the good-suffix table: one column for each position of the pattern.</summary>
    public const int Suffix = 0, Shift = 1;

    /// <summary>The characters of the pattern, each once, in order of first appearance.</summary>
    public static string DistinctCharacters(TracedText pattern)
    {
        string seen = "";
        for (int k = 0; k < pattern.Length; k++)
        {
            if (!seen.Contains(pattern.Peek(k))) seen += pattern.Peek(k);
        }
        return seen;
    }

    /// <summary>The table column for a character: its own, or the last one if the pattern does not contain it.</summary>
    private static int ColumnOf(string alphabet, char ch)
    {
        int index = alphabet.IndexOf(ch);
        return index >= 0 ? index : alphabet.Length;
    }

    /// <summary>Where each character occurs last in the pattern; -1 for a character it does not contain.</summary>
    public static TracedGrid BadCharacterTable(TracedText pattern, string alphabet, Tracer t)
    {
        var labels = alphabet.Select(ch => ch.ToString()).ToList();
        labels.Add("other");
        TracedGrid last = t.Table("last", ["last"], labels);
        last.Set(0, alphabet.Length, -1);
        for (int k = 0; k < pattern.Length; k++)
        {
            char ch = pattern.Get(k);
            last.Set(0, ColumnOf(alphabet, ch), k); // a later occurrence overwrites an earlier one
        }
        return last;
    }

    /// <summary>
    /// How far the pattern may slide when the comparison fails at position j, after the part right of j matched.
    /// Row suffix holds, for each position i, the length of the longest stretch ending at i
    /// that is also a suffix of the pattern. Row shift is worked out from it.
    /// </summary>
    public static TracedGrid GoodSuffixTable(TracedText pattern, Tracer t)
    {
        int m = pattern.Length;
        TracedGrid table = t.Table("good suffix", ["suffix", "shift"], pattern.ToString().Select(ch => ch.ToString()).ToList());
        table.Set(Suffix, m - 1, m);
        for (int i = m - 2; i >= 0; i--)
        {
            int length = 0; // compared directly; it can be done in linear time, as for the Z algorithm
            while (length <= i && pattern.Equal(i - length, pattern, m - 1 - length)) length++;
            table.Set(Suffix, i, length);
        }

        // No other copy of the matched part: slide until the longest prefix of the pattern that is
        // also a suffix of it (a border) lines up with the end of the matched part, or past it all.
        int j = 0;
        for (int border = m - 1; border >= 0; border--)
        {
            if (border == 0 || table.Get(Suffix, border - 1) == border)
            {
                while (j < m - border) // the matched part, m - 1 - j characters, is at least as long as the border
                {
                    table.Set(Shift, j, m - border);
                    j++;
                }
            }
        }

        // Another copy of the matched suffix ends at i: slide it under the text that matched.
        // Copies nearer the end come later and give smaller shifts, so they win.
        for (int i = 0; i < m - 1; i++)
        {
            int length = table.Get(Suffix, i);
            table.Set(Shift, m - 1 - length, m - 1 - i);
        }
        return table;
    }

    /// <summary>Every position of the text at which the pattern occurs.</summary>
    public static List<int> FindAll(TracedText text, TracedText pattern, string alphabet, TracedGrid last, TracedGrid good, Tracer t)
    {
        int n = text.Length;
        int m = pattern.Length;
        var found = new List<int>();
        int start = 0;
        while (start + m <= n)
        {
            pattern.Align(text, start);
            int j = m - 1;
            while (j >= 0 && text.Equal(start + j, pattern, j)) j--; // right to left
            if (j < 0)
            {
                found.Add(start);
                for (int i = start; i < start + m; i++) text.Mark(i, "done");
                t.Set("matches", string.Join(", ", found));
                start += good.Get(Shift, 0);
                continue;
            }
            // The text character that failed: line it up with its last occurrence in the pattern.
            char ch = text.Get(start + j);
            int badShift = j - last.Get(0, ColumnOf(alphabet, ch)); // zero or negative if that occurrence is to the right
            int goodShift = good.Get(Shift, j);
            t.Set("bad character", badShift);
            t.Set("good suffix", goodShift);
            start += Math.Max(badShift, goodShift);
        }
        return found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        TracedText pattern = t.Text("pattern", input.GetProperty("pattern").GetString()!);
        string alphabet = DistinctCharacters(pattern);
        TracedGrid last = BadCharacterTable(pattern, alphabet, t);
        TracedGrid good = GoodSuffixTable(pattern, t);
        List<int> found = FindAll(text, pattern, alphabet, last, good, t);
        if (found.Count == 0) t.Note("The pattern does not occur in the text");
    }
}
