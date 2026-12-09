// Manacher: the longest palindromic substring in linear time, by reusing the palindromes already found.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class Manacher
{
    /// <summary>Any character will do: separators are only ever compared with separators.</summary>
    public const char Separator = '#';

    /// <summary>
    /// The longest substring of the text that reads the same in both directions; the first, if several.
    /// The work is done on the text with a separator before, between and after its characters:
    /// ABBA becomes #A#B#B#A#. There every palindrome has odd length and a single centre, on a
    /// letter or on a separator, and its radius is the length of the palindrome in the text.
    /// </summary>
    public static string LongestPalindrome(string text, Tracer t)
    {
        var padded = new StringBuilder().Append(Separator);
        foreach (char ch in text)
        {
            padded.Append(ch).Append(Separator);
        }
        TracedText s = t.Text("text", padded.ToString());
        int n = s.Length;
        var characters = s.ToString().Select(ch => ch.ToString()).ToList();
        TracedGrid radius = t.Table("radius", ["radius"], characters);
        int centre = 0; // of the palindromes found so far, the one that reaches furthest right
        int right = 0; // is s[2 * centre - right .. right]
        int best = 0; // the centre with the largest radius
        for (int i = 0; i < n; i++)
        {
            s.Pointer("i", i);
            int r = 0;
            if (i < right)
            {
                // Inside that palindrome, i is the mirror image of 2 * centre - i.
                int mirrored = radius.Get(0, 2 * centre - i);
                if (mirrored < right - i)
                {
                    radius.Set(0, i, mirrored); // the mirrored palindrome fits inside: nothing to compare
                    continue;
                }
                r = right - i; // it reaches the edge: at least this much, maybe more
            }
            while (i - r - 1 >= 0 && i + r + 1 < n && s.Equal(i - r - 1, s, i + r + 1)) r++;
            radius.Set(0, i, r);
            if (i + r > right)
            {
                centre = i;
                right = i + r;
                s.Range("palindrome", centre - r, right);
                s.Pointer("centre", centre);
            }
            if (r > radius.Value(0, best)) best = i;
        }
        int length = radius.Value(0, best);
        for (int k = best - length + 1; k < best + length; k += 2) // the letters between the separators
        {
            s.Mark(k, "path");
        }
        int start = (best - length) / 2; // back from positions with separators to positions in the text
        string answer = text.Substring(start, length);
        t.Set("longest palindrome", answer);
        return answer;
    }

    public static void Run(JsonElement input, Tracer t) =>
        LongestPalindrome(input.GetProperty("text").GetString()!, t);
}
