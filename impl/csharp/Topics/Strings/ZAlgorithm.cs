// Z algorithm: for every position of a string, how far the text from there on agrees with the string's start.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class ZAlgorithm
{
    /// <summary>Must occur in neither the pattern nor the text.</summary>
    public const char Separator = '$';

    /// <summary>
    /// z[i] is the length of the longest stretch starting at i that is also a prefix of s.
    /// z[0] is left empty: the whole string agrees with itself and that says nothing.
    /// </summary>
    public static TracedGrid ZArray(TracedText s, Tracer t)
    {
        int n = s.Length;
        var characters = s.ToString().Select(ch => ch.ToString()).ToList();
        TracedGrid z = t.Table("z", ["z"], characters);
        int left = 0; // the Z-box s[left..right] is a copy of the prefix s[0..right-left],
        int right = 0; // and of all such copies found so far it is the one that reaches furthest right
        for (int i = 1; i < n; i++)
        {
            s.Pointer("i", i);
            int length = 0;
            if (i <= right)
            {
                // Inside the box, position i looks like position i - left of the prefix.
                int mirrored = z.Get(0, i - left);
                if (mirrored < right - i + 1)
                {
                    z.Set(0, i, mirrored); // that stretch ends inside the box: nothing to compare
                    continue;
                }
                length = right - i + 1; // it reaches the end of the box: carry on from there
            }
            while (i + length < n && s.Equal(length, s, i + length)) length++;
            z.Set(0, i, length);
            if (length > 0 && i + length - 1 > right)
            {
                left = i;
                right = i + length - 1;
                s.Range("box", left, right);
                s.Range("prefix", 0, right - left);
            }
        }
        return z;
    }

    /// <summary>Every position of the text at which the pattern occurs.</summary>
    public static List<int> FindAll(string text, string pattern, Tracer t)
    {
        int m = pattern.Length;
        TracedText s = t.Text("string", pattern + Separator + text);
        TracedGrid z = ZArray(s, t);
        var found = new List<int>();
        for (int i = m + 1; i < s.Length; i++)
        {
            if (z.Value(0, i) == m) // the whole pattern is repeated here
            {
                found.Add(i - m - 1);
                for (int k = i; k < i + m; k++) s.Mark(k, "done");
                t.Set("matches", string.Join(", ", found));
            }
        }
        return found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string text = input.GetProperty("text").GetString()!;
        if (input.TryGetProperty("pattern", out JsonElement pattern))
        {
            List<int> found = FindAll(text, pattern.GetString()!, t);
            if (found.Count == 0) t.Note("The pattern does not occur in the text");
        }
        else
        {
            ZArray(t.Text("string", text), t);
        }
    }
}
