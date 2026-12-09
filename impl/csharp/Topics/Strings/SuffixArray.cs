// Suffix array: the suffixes of a text in sorted order, built by prefix doubling, with Kasai's LCP array and a search.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class SuffixArray
{
    public const int Rank = 0, Next = 1; // the rows of the table of keys: one column for each position of the text
    public const int Sa = 0, Lcp = 1; // the rows of the table of sorted suffixes: one column for each place in the order

    /// <summary>
    /// Sort the suffixes of a non-empty text by prefix doubling.
    /// Returns two tables. Row <c>sa</c> of the second lists the starting positions of the suffixes
    /// in sorted order; row <c>rank</c> of the first ends as its inverse, the place of every suffix
    /// in that order.
    /// </summary>
    public static (TracedGrid Keys, TracedGrid Order) Build(TracedText text, Tracer t)
    {
        int n = text.Length;
        string s = text.ToString();
        TracedGrid keys = t.Table("keys", ["rank", "next"], s.Select(ch => ch.ToString()).ToList());
        TracedGrid order = t.Table("sorted", ["sa", "lcp"], Enumerable.Range(0, n).Select(j => j.ToString()).ToList());

        // To begin with, a suffix is ranked by its first character alone.
        t.Note("Rank every suffix by its first character");
        string letters = string.Concat(s.Distinct().Order());
        for (int i = 0; i < n; i++)
        {
            keys.Set(Rank, i, letters.IndexOf(s[i]));
        }

        (int, int) Pair(int i) => (keys.Value(Rank, i), keys.Value(Next, i));

        var settled = new bool[n]; // by place in the order: is the suffix there in its final place?
        int k = 1; // the ranks say how the suffixes compare on their first k characters
        while (true)
        {
            // The first 2k characters of a suffix are its first k, then the first k of the suffix
            // k places on. A suffix that ends before that gets -1, which sorts before every rank.
            t.Note($"Sort by the first {2 * k} characters: pair each rank with the rank {k} to its right");
            for (int i = 0; i < n; i++)
            {
                keys.Set(Next, i, i + k < n ? keys.Value(Rank, i + k) : -1);
            }
            List<int> byPair = Enumerable.Range(0, n).ToList();
            byPair.Sort((a, b) => (Pair(a), a).CompareTo((Pair(b), b)));
            for (int j = 0; j < n; j++)
            {
                order.Set(Sa, j, byPair[j]);
            }

            // Number the pairs in sorted order. Equal pairs are equal first 2k characters: one rank.
            var ranks = new int[n]; // by place in the order
            for (int j = 1; j < n; j++)
            {
                ranks[j] = Pair(byPair[j]) == Pair(byPair[j - 1]) ? ranks[j - 1] : ranks[j - 1] + 1;
            }
            for (int j = 0; j < n; j++)
            {
                keys.Set(Rank, byPair[j], ranks[j]);
                bool alone = (j == 0 || ranks[j - 1] != ranks[j]) && (j == n - 1 || ranks[j + 1] != ranks[j]);
                if (alone && !settled[j])
                {
                    order.Mark(Sa, j, "done"); // no other suffix shares its rank: it will not move again
                    settled[j] = true;
                }
            }
            if (ranks[n - 1] == n - 1) break; // every suffix has a rank of its own: the order is final
            k *= 2;
        }
        return (keys, order);
    }

    /// <summary>
    /// Kasai's algorithm: fill row <c>lcp</c>.
    /// Entry j is the number of leading characters that the suffix in place j shares with the
    /// suffix in place j - 1, its neighbour in sorted order.
    /// </summary>
    public static void LcpArray(TracedText text, TracedGrid keys, TracedGrid order)
    {
        int n = text.Length;
        order.Set(Lcp, 0, 0); // the first suffix has none before it
        int shared = 0;
        for (int i = 0; i < n; i++) // the suffixes in the order of the text: each is the one before with a character removed
        {
            int j = keys.Get(Rank, i);
            if (j == 0)
            {
                shared = 0;
                continue;
            }
            int neighbour = order.Get(Sa, j - 1);
            text.Range("suffix", i, n - 1);
            text.Range("neighbour", neighbour, n - 1);
            while (i + shared < n && neighbour + shared < n && text.Equal(i + shared, text, neighbour + shared))
            {
                shared++;
            }
            order.Set(Lcp, j, shared);
            if (shared > 0) shared--; // the next suffix keeps all but the first of these characters
        }
        text.Range("suffix", 0, -1);
        text.Range("neighbour", 0, -1);
    }

    /// <summary>The longest substring that occurs at least twice: the largest entry of row <c>lcp</c>.</summary>
    public static string LongestRepeat(TracedText text, TracedGrid order, Tracer t)
    {
        int best = 0;
        for (int j = 1; j < text.Length; j++)
        {
            if (order.Value(Lcp, j) > order.Value(Lcp, best)) best = j;
        }
        int length = order.Value(Lcp, best);
        if (length == 0)
        {
            t.Note("Every entry of lcp is 0: no character occurs twice");
            return "";
        }
        int start = order.Value(Sa, best);
        order.Mark(Lcp, best, "path");
        text.Range("repeat", start, start + length - 1);
        string repeat = text.ToString().Substring(start, length);
        t.Note($"The largest entry of lcp is {length}: \"{repeat}\" is the longest substring that occurs twice");
        return repeat;
    }

    /// <summary>
    /// Compare the suffix that starts at <paramref name="start"/> with the pattern.
    /// Returns -1 if the suffix sorts before the pattern, 0 if it begins with the pattern,
    /// and 1 if it sorts after it.
    /// </summary>
    public static int Compare(TracedText text, int start, TracedText pattern)
    {
        pattern.Align(text, start);
        for (int c = 0; c < pattern.Length; c++)
        {
            if (start + c == text.Length)
            {
                return -1; // the suffix ran out first: a string sorts before any longer string it begins
            }
            if (!text.Equal(start + c, pattern, c))
            {
                return text.Peek(start + c) < pattern.Peek(c) ? -1 : 1;
            }
        }
        return 0;
    }

    /// <summary>Every position at which the non-empty pattern occurs in the text, in increasing order.</summary>
    public static List<int> FindAll(TracedText text, TracedText pattern, TracedGrid order, Tracer t)
    {
        int n = text.Length;
        int m = pattern.Length;
        // Binary search for the first suffix that does not sort before the pattern: its place is in lo..hi.
        int lo = 0, hi = n;
        bool begins = false; // does the suffix in place hi begin with the pattern?
        t.Set("lo", lo);
        t.Set("hi", hi);
        while (lo < hi)
        {
            int mid = (lo + hi) / 2;
            int start = order.Get(Sa, mid);
            int verdict = Compare(text, start, pattern);
            if (verdict < 0)
            {
                lo = mid + 1;
                t.Set("lo", lo);
            }
            else
            {
                hi = mid;
                begins = verdict == 0;
                t.Set("hi", hi);
            }
        }

        // The suffixes that begin with the pattern stand together in the order, and lcp says where they stop.
        var found = new List<int>();
        if (begins)
        {
            int j = lo;
            found.Add(order.Value(Sa, j));
            order.Mark(Sa, j, "path");
            j++;
            while (j < n && order.Get(Lcp, j) >= m)
            {
                found.Add(order.Value(Sa, j));
                order.Mark(Sa, j, "path");
                j++;
            }
        }
        found.Sort();
        return found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        TracedText? pattern = input.TryGetProperty("pattern", out JsonElement given) ? t.Text("pattern", given.GetString()!) : null;
        var (keys, order) = Build(text, t);
        LcpArray(text, keys, order);
        if (pattern is not null)
        {
            List<int> found = FindAll(text, pattern, order, t);
            if (found.Count > 0)
            {
                t.Set("matches", string.Join(", ", found));
            }
            else
            {
                t.Note("The pattern does not occur in the text");
            }
        }
        else
        {
            LongestRepeat(text, order, t);
        }
    }
}
