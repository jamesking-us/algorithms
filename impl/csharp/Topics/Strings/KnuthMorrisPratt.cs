// Knuth-Morris-Pratt: find a pattern without ever moving backwards in the text.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class KnuthMorrisPratt
{
    /// <summary>
    /// For every prefix of the pattern, the length of its longest border.
    /// A border of a string is a proper prefix of it that is also a suffix of it: ABAB has the
    /// border AB. Entry k of the table is about the prefix that ends at pattern[k].
    /// </summary>
    public static TracedGrid FailureFunction(TracedText pattern, Tracer t)
    {
        int m = pattern.Length;
        var characters = pattern.ToString().Select(ch => ch.ToString()).ToList();
        TracedGrid failure = t.Table("failure", ["border"], characters);
        failure.Set(0, 0, 0); // one character has no proper prefix
        int length = 0; // the border of pattern[0..k-1] that pattern[k] may extend
        int k = 1;
        while (k < m)
        {
            if (pattern.Equal(k, pattern, length))
            {
                length++;
                failure.Set(0, k, length);
                k++;
                pattern.Range("prefix", 0, length - 1);
                pattern.Range("suffix", k - length, k - 1);
            }
            else if (length > 0)
            {
                length = failure.Get(0, length - 1); // try the next shorter border
                pattern.Range("prefix", 0, length - 1);
                pattern.Range("suffix", k - length, k - 1);
            }
            else
            {
                failure.Set(0, k, 0);
                k++;
            }
        }
        if (length > 0)
        {
            pattern.Range("prefix", 0, -1);
            pattern.Range("suffix", 0, -1);
        }
        return failure;
    }

    /// <summary>Every position of the text at which the pattern occurs.</summary>
    public static List<int> FindAll(TracedText text, TracedText pattern, TracedGrid failure, Tracer t)
    {
        int n = text.Length;
        int m = pattern.Length;
        var found = new List<int>();
        int i = 0; // the next character of the text to look at; it never moves back
        int j = 0; // how many characters of the pattern match the text just before i
        text.Pointer("i", i);
        pattern.Pointer("j", j);
        while (n - i >= m - j) // the rest of the pattern still fits in the rest of the text
        {
            pattern.Align(text, i - j);
            while (j < m && text.Equal(i, pattern, j))
            {
                i++;
                j++;
                text.Pointer("i", i);
                pattern.Pointer("j", j);
            }
            if (j == m)
            {
                found.Add(i - m);
                for (int position = i - m; position < i; position++) text.Mark(position, "done");
                t.Set("matches", string.Join(", ", found));
            }
            if (j > 0)
            {
                j = failure.Get(0, j - 1); // what matched ends with a border: keep that much
                pattern.Pointer("j", j);
            }
            else
            {
                i++; // not even the first character matched
                text.Pointer("i", i);
            }
        }
        return found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        TracedText pattern = t.Text("pattern", input.GetProperty("pattern").GetString()!);
        TracedGrid failure = FailureFunction(pattern, t);
        List<int> found = FindAll(text, pattern, failure, t);
        if (found.Count == 0) t.Note("The pattern does not occur in the text");
    }
}
