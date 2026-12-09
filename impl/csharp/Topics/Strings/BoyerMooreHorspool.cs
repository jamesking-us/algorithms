// Boyer-Moore-Horspool: compare from the pattern's right end, and let one text character say how far to slide.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class BoyerMooreHorspool
{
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

    /// <summary>
    /// How far the pattern may slide when a given character of the text is under its last position.
    /// A character that occurs in the pattern, not counting the pattern's last position, slides
    /// the pattern until its rightmost such occurrence is under that text character. Any other
    /// character lets the pattern slide past it: the whole length.
    /// </summary>
    public static TracedGrid ShiftTable(TracedText pattern, string alphabet, Tracer t)
    {
        int m = pattern.Length;
        var labels = alphabet.Select(ch => ch.ToString()).ToList();
        labels.Add("other");
        TracedGrid shift = t.Table("shift", ["shift"], labels);
        for (int column = 0; column < labels.Count; column++)
        {
            shift.Set(0, column, m);
        }
        for (int k = 0; k < m - 1; k++)
        {
            char ch = pattern.Get(k);
            shift.Set(0, ColumnOf(alphabet, ch), m - 1 - k); // a later occurrence overwrites an earlier one
        }
        return shift;
    }

    /// <summary>Every position of the text at which the pattern occurs.</summary>
    public static List<int> FindAll(TracedText text, TracedText pattern, string alphabet, TracedGrid shift, Tracer t)
    {
        int n = text.Length;
        int m = pattern.Length;
        var found = new List<int>();
        int start = 0;
        while (start + m <= n)
        {
            pattern.Align(text, start);
            int k = m - 1;
            while (k >= 0 && text.Equal(start + k, pattern, k)) k--; // right to left
            if (k < 0)
            {
                found.Add(start);
                for (int i = start; i < start + m; i++) text.Mark(i, "done");
                t.Set("matches", string.Join(", ", found));
            }
            char last = text.Get(start + m - 1); // the text character under the pattern's last position
            start += shift.Get(0, ColumnOf(alphabet, last));
        }
        return found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        TracedText pattern = t.Text("pattern", input.GetProperty("pattern").GetString()!);
        string alphabet = DistinctCharacters(pattern);
        TracedGrid shift = ShiftTable(pattern, alphabet, t);
        List<int> found = FindAll(text, pattern, alphabet, shift, t);
        if (found.Count == 0) t.Note("The pattern does not occur in the text");
    }
}
