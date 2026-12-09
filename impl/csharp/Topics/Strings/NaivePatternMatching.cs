// Naive pattern matching: try the pattern at every position of the text, one after another.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class NaivePatternMatching
{
    /// <summary>Every position of the text at which the pattern occurs.</summary>
    public static List<int> FindAll(TracedText text, TracedText pattern, Tracer t)
    {
        int n = text.Length;
        int m = pattern.Length;
        var found = new List<int>();
        for (int start = 0; start + m <= n; start++)
        {
            pattern.Align(text, start);
            int matched = 0;
            while (matched < m && text.Equal(start + matched, pattern, matched)) matched++;
            if (matched == m)
            {
                found.Add(start);
                for (int i = start; i < start + m; i++) text.Mark(i, "done");
                t.Set("matches", string.Join(", ", found));
            }
        }
        return found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        TracedText pattern = t.Text("pattern", input.GetProperty("pattern").GetString()!);
        List<int> found = FindAll(text, pattern, t);
        if (found.Count == 0) t.Note("The pattern does not occur in the text");
    }
}
