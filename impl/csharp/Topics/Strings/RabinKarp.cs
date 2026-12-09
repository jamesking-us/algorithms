// Rabin-Karp: compare one number per position, a rolling hash, and characters only when the numbers agree.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class RabinKarp
{
    /// <summary>A string is read as a number with one base-256 digit per character.</summary>
    public const int Base = 256;

    /// <summary>A small prime: the hashes stay readable, and now and then two strings share one.</summary>
    public const int Modulus = 101;

    /// <summary>The first <paramref name="length"/> characters, read as a number in base Base, modulo Modulus.</summary>
    public static int HashOf(TracedText s, int length)
    {
        int value = 0;
        for (int k = 0; k < length; k++)
        {
            value = (value * Base + s.Get(k)) % Modulus;
        }
        return value;
    }

    /// <summary>Every position of the text at which the pattern occurs.</summary>
    public static List<int> FindAll(TracedText text, TracedText pattern, Tracer t)
    {
        int n = text.Length;
        int m = pattern.Length;
        var found = new List<int>();
        if (m > n) return found;
        int high = 1; // the weight of a window's first character: Base^(m-1) mod Modulus
        for (int k = 0; k < m - 1; k++) high = high * Base % Modulus;
        int target = HashOf(pattern, m);
        t.Set("pattern hash", target);
        int window = HashOf(text, m);
        int spurious = 0;
        for (int start = 0; start + m <= n; start++)
        {
            text.Range("window", start, start + m - 1);
            t.Set("window hash", window);
            if (window == target)
            {
                // Equal hashes only say that the strings may be equal: compare them.
                pattern.Align(text, start);
                int matched = 0;
                while (matched < m && text.Equal(start + matched, pattern, matched)) matched++;
                if (matched == m)
                {
                    found.Add(start);
                    for (int i = start; i < start + m; i++) text.Mark(i, "done");
                    t.Set("matches", string.Join(", ", found));
                }
                else
                {
                    spurious++;
                    t.Set("spurious hits", spurious);
                }
            }
            if (start + m < n)
            {
                // Roll the hash: take out the character that leaves the window, bring in the next one.
                int leaving = text.Get(start);
                int entering = text.Get(start + m);
                window = (window + Modulus - leaving * high % Modulus) % Modulus;
                window = (window * Base + entering) % Modulus;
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
