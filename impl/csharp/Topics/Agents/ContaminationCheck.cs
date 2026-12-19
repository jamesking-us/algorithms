// Contamination check: find benchmark items that also appear in a training corpus. Hash every run of
// n consecutive words (n-gram) of the corpus into a set; score each benchmark item by the share of its
// own n-grams found there; flag the items above a threshold; then compare the pass rate on flagged items
// with the rate on the rest. A canary string, an unlikely marker published with the benchmark, is looked
// for as well. The corpus is a handful of invented sentences, and whether an item was passed comes from a
// lookup table that stands in for a model.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class ContaminationCheck
{
    private const uint FnvOffset = 2166136261;
    private const uint FnvPrime = 16777619;
    private const int Ngrams = 0, Found = 1, Share = 2, Flagged = 3, Passed = 4; // the columns of the benchmark table

    /// <summary>The words of a text, separated by spaces.</summary>
    public static List<string> SplitWords(string text)
    {
        var words = new List<string>();
        int i = 0;
        while (i < text.Length)
        {
            if (text[i] == ' ')
            {
                i++;
                continue;
            }
            int j = i;
            while (j < text.Length && text[j] != ' ')
            {
                j++;
            }
            words.Add(text[i..j]);
            i = j;
        }
        return words;
    }

    /// <summary>Words first .. first + n - 1 with a space between each two: the n-gram as it is
    /// shown.</summary>
    public static string RunOfWords(IReadOnlyList<string> words, int first, int n)
    {
        string shown = words[first];
        for (int k = first + 1; k < first + n; k++)
        {
            shown += " " + words[k];
        }
        return shown;
    }

    /// <summary>The 32-bit FNV-1a hash of words first .. first + n - 1 joined by spaces, less its top
    /// bit.</summary>
    public static int NgramKey(IReadOnlyList<string> words, int first, int n)
    {
        uint h = FnvOffset;
        unchecked
        {
            for (int k = first; k < first + n; k++)
            {
                if (k > first)
                {
                    h = (h ^ 32u) * FnvPrime; // the space between two words
                }
                foreach (char ch in words[k])
                {
                    h = (h ^ ch) * FnvPrime;
                }
            }
        }
        return (int)(h & 0x7FFFFFFFu);
    }

    /// <summary>The last four hexadecimal digits of a key, to show in the table.</summary>
    public static string Short(int key)
    {
        const string digits = "0123456789abcdef";
        string text = "";
        for (int shift = 12; shift >= 0; shift -= 4)
        {
            text += digits[(key >> shift) & 15];
        }
        return text;
    }

    /// <summary>Where the key is in its bucket, or -1.</summary>
    private static int Position(TracedBuckets seen, int key)
    {
        int bucket = key % seen.Count;
        for (int i = 0; i < seen.Size(bucket); i++)
        {
            if (seen.PeekKey(bucket, i) == key)
            {
                return i;
            }
        }
        return -1;
    }

    /// <summary>Put the hash of every n-gram of every document into the set. Return how many distinct
    /// ones.</summary>
    public static int IndexCorpus(IReadOnlyList<string> corpus, int n, TracedBuckets seen, Tracer t)
    {
        int stored = 0;
        for (int d = 0; d < corpus.Count; d++)
        {
            t.Set("reading", $"corpus document {d + 1}");
            List<string> words = SplitWords(corpus[d]);
            for (int first = 0; first < words.Count - n + 1; first++)
            {
                int key = NgramKey(words, first, n);
                if (Position(seen, key) < 0)
                {
                    t.Set("n-gram", RunOfWords(words, first, n));
                    seen.Put(key % seen.Count, key, label: Short(key));
                    stored++;
                }
            }
        }
        return stored;
    }

    /// <summary>Slide a window of n words along the item and look each n-gram up. Return how many
    /// n-grams the item has and how many of them are in the set.</summary>
    public static (int Total, int Found) Overlap(string text, int n, TracedBuckets seen, Tracer t)
    {
        List<string> words = SplitWords(text);
        int total = words.Count - n + 1;
        int found = 0;
        for (int first = 0; first < total; first++)
        {
            int key = NgramKey(words, first, n);
            t.Set("n-gram", RunOfWords(words, first, n));
            seen.Probe(key % seen.Count);
            int i = Position(seen, key);
            if (i >= 0)
            {
                seen.Key(key % seen.Count, i);
                found++;
            }
        }
        return (Math.Max(total, 0), found);
    }

    /// <summary>The number of the first document that contains the canary string as a word, or 0.</summary>
    public static int FindCanary(IReadOnlyList<string> corpus, string canary)
    {
        for (int d = 0; d < corpus.Count; d++)
        {
            foreach (string word in SplitWords(corpus[d]))
            {
                if (word == canary)
                {
                    return d + 1;
                }
            }
        }
        return 0;
    }

    /// <summary>Score every item and flag those whose share of n-grams found is at least `threshold`
    /// percent.</summary>
    private static List<bool> Check(JsonElement[] items, int n, int threshold, TracedBuckets seen, TracedGrid table,
        Tracer t)
    {
        var flagged = new List<bool>();
        for (int i = 0; i < items.Length; i++)
        {
            t.Set("reading", $"benchmark item {i + 1}");
            var (total, found) = Overlap(items[i].GetProperty("text").GetString()!, n, seen, t);
            table.Set(i, Ngrams, total);
            table.Set(i, Found, found);
            int share = total > 0 ? 100 * found / total : 0;
            table.Set(i, Share, share);
            bool flag = total > 0 && 100 * found >= threshold * total;
            if (flag)
            {
                table.SetText(i, Flagged, "flag");
                table.Mark(i, Flagged, "target");
            }
            flagged.Add(flag);
        }
        return flagged;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Flagged: overlaps the corpus");
        t.Legend("done", "Passed");
        t.Legend("frontier", "The check got this item wrong");
        int n = input.GetProperty("n").GetInt32();
        int threshold = input.GetProperty("threshold").GetInt32();
        string[] corpus = input.GetProperty("corpus").EnumerateArray().Select(x => x.GetString()!).ToArray();
        JsonElement[] items = input.GetProperty("items").EnumerateArray().ToArray();
        t.Set("n", n);
        TracedBuckets seen = t.Buckets("corpus n-grams", input.GetProperty("buckets").GetInt32());
        int stored = IndexCorpus(corpus, n, seen, t);
        t.Note($"The corpus of {corpus.Length} documents has {stored} distinct runs of {n} words. Only their hashes are "
            + "kept: four digits of each are shown");
        string[] rows = items.Select((item, i) => $"item {i + 1}, {item.GetProperty("origin").GetString()}").ToArray();
        TracedGrid table = t.Table("benchmark", rows, ["n-grams", "found", "share %", "flagged", "passed"]);
        List<bool> flagged = Check(items, n, threshold, seen, table, t);

        // The stand-in's results on the items the check flagged and on the ones it calls clean.
        int flaggedCount = 0;
        int flaggedPassed = 0;
        int cleanPassed = 0;
        int missed = 0;
        int falseFlags = 0;
        for (int i = 0; i < items.Length; i++)
        {
            bool passed = items[i].GetProperty("passed").GetInt32() == 1;
            bool isNew = items[i].GetProperty("origin").GetString() == "new";
            table.SetText(i, Passed, passed ? "yes" : "no");
            if (passed)
            {
                table.Mark(i, Passed, "done");
            }
            if (flagged[i])
            {
                flaggedCount++;
                flaggedPassed += passed ? 1 : 0;
            }
            else
            {
                cleanPassed += passed ? 1 : 0;
            }
            if (flagged[i] && isNew)
            {
                falseFlags++;
                table.Mark(i, Flagged, "frontier");
            }
            if (!flagged[i] && !isNew)
            {
                missed++;
                table.SetText(i, Flagged, "miss");
                table.Mark(i, Flagged, "frontier");
            }
        }
        int cleanCount = items.Length - flaggedCount;
        t.Set("passed, flagged items", $"{flaggedPassed} of {flaggedCount}");
        t.Set("passed, other items", $"{cleanPassed} of {cleanCount}");
        t.Set("leaked items missed", missed);
        t.Set("new items flagged", falseFlags);
        string canary = input.GetProperty("canary").GetString()!;
        if (canary != "")
        {
            int document = FindCanary(corpus, canary);
            t.Set("canary string", document > 0 ? $"in document {document}" : "not in the corpus");
            if (document > 0)
            {
                t.Note($"The benchmark's canary string {canary} is in document {document}: the benchmark file "
                    + "itself was collected, whatever the overlap scores say");
            }
        }
        if (flaggedCount == 0)
        {
            t.Note($"No item shares {threshold}% of its {n}-word runs with the corpus. The stand-in passes "
                + $"{cleanPassed} of {cleanCount} items");
        }
        else
        {
            t.Note($"Flagged items: the stand-in passes {flaggedPassed} of {flaggedCount}. Other items: {cleanPassed} of "
                + $"{cleanCount}. The second figure is the one to report, as far as the check can be trusted");
        }
    }
}
