// Word break: can a string be split into dictionary words? Decide it for every prefix, shortest first.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class WordBreak
{
    /// <summary>Return dictionary words that, written one after another, spell s, or null if no words do.</summary>
    public static List<string>? Solve(string s, List<string> words, Tracer t)
    {
        int n = s.Length;
        TracedText text = t.Text("text", s);
        // Row 0, column e: 1 if the first e characters split into words. Row k + 1: what words[k] says there.
        var rowLabels = new List<string> { "split" };
        rowLabels.AddRange(words);
        var colLabels = new List<string> { "" };
        colLabels.AddRange(s.Select(ch => ch.ToString()));
        TracedGrid dp = t.Table("dp", rowLabels, colLabels);
        dp.Set(0, 0, 1); // the empty prefix needs no words

        for (int end = 1; end <= n; end++)
        {
            int splits = 0;
            for (int k = 0; k < words.Count; k++)
            {
                string word = words[k];
                int begin = end - word.Length;
                if (begin < 0)
                {
                    continue; // the word is longer than the prefix
                }
                text.Range("word", begin, end - 1);
                if (string.CompareOrdinal(s, begin, word, 0, word.Length) == 0)
                {
                    int before = dp.Get(0, begin); // can the text before this word be split?
                    dp.Set(k + 1, end, before);
                    if (before == 1)
                    {
                        splits = 1;
                    }
                }
            }
            dp.Set(0, end, splits);
        }
        text.Range("word", 1, 0);

        if (dp.Value(0, n) == 0)
        {
            t.Note("No split into dictionary words covers the whole text");
            return null;
        }

        // Walk back from the end: a 1 in a word's row says that word can end the split there.
        var sentence = new List<string>();
        int at = n;
        dp.Mark(0, at, "path");
        while (at > 0)
        {
            int k = 0;
            while (dp.Value(k + 1, at) != 1)
            {
                k++;
            }
            dp.Mark(k + 1, at, "path");
            int begin = at - words[k].Length;
            text.Range("word", begin, at - 1);
            sentence.Add(words[k]);
            at = begin;
            dp.Mark(0, at, "path");
        }
        text.Range("word", 1, 0);
        sentence.Reverse();
        t.Set("words", string.Join(" ", sentence));
        return sentence;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("text").GetString()!,
            input.GetProperty("words").EnumerateArray().Select(w => w.GetString()!).ToList(), t);
}
