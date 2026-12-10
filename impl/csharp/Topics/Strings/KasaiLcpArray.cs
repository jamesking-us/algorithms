// Kasai's algorithm: the LCP array of a text from its suffix array in O(n), carrying the shared length from one suffix to the next.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class KasaiLcpArray
{
    public const int Sa = 0, Lcp = 1; // the rows of the table of sorted suffixes: one column for each place in the order

    /// <summary>The suffix array, by plain comparison of the suffixes: the input to Kasai's algorithm, not part of it.</summary>
    public static List<int> SortedSuffixes(string s)
    {
        List<int> order = Enumerable.Range(0, s.Length).ToList();
        order.Sort((a, b) => string.CompareOrdinal(s, a, s, b, s.Length));
        return order;
    }

    /// <summary>
    /// Fill row <c>lcp</c> of <paramref name="order"/>: entry k is how many leading characters the suffix in place k
    /// shares with the suffix in place k - 1, its neighbour in sorted order. Entry 0 is 0.
    /// The suffixes are taken in the order of the text, so that each is the one before with its first
    /// character removed, and the shared length h carries over less one.
    /// </summary>
    public static List<int> LcpArray(TracedText text, TracedGrid order, TracedGrid rank, Tracer t)
    {
        int n = text.Length;
        string s = text.ToString();
        TracedText suffix = t.Text("suffix", s); // the suffix at i, whose first character is cut off as i moves on
        TracedText neighbour = t.Text("neighbour", ""); // the suffix just before it in sorted order
        neighbour.Align(suffix, 0);
        order.Set(Lcp, 0, 0); // the first suffix has nothing before it
        int h = 0;
        t.Set("h", h);
        int shown = 0; // how many characters the range "first h" covers
        for (int i = 0; i < n; i++)
        {
            if (i > 0)
            {
                suffix.Remove(0); // the h - 1 characters still marked are still shared, with the new neighbour too
            }
            text.Pointer("i", i);
            int k = rank.Get(0, i);
            int j = -1;
            if (k == 0)
            {
                h = 0; // the smallest suffix has no neighbour (h is already 0: a larger h would put a suffix before it)
                text.Pointer("j", j);
                neighbour.Clear();
            }
            else
            {
                j = order.Get(Sa, k - 1);
                text.Pointer("j", j);
                neighbour.Splice(0, neighbour.Length, s[j..]);
            }
            if (h > 0 || shown > 0)
            {
                neighbour.Range("first h", 0, h - 1); // known to be shared before any comparison
                shown = h;
            }
            if (k == 0) continue;
            while (i + h < n && j + h < n && suffix.Equal(h, neighbour, h))
            {
                suffix.Mark(h, "done");
                h++;
            }
            order.Set(Lcp, k, h);
            if (h > 0)
            {
                h--; // the next suffix keeps all but the first of these characters
            }
            t.Set("h", h);
        }
        text.Pointer("i", -1);
        text.Pointer("j", -1);
        if (shown > 0) neighbour.Range("first h", 0, -1);
        return Enumerable.Range(0, n).Select(k => order.Value(Lcp, k)).ToList();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Shared");
        string s = input.GetProperty("text").GetString()!;
        int n = s.Length;
        TracedText text = t.Text("text", s);
        TracedGrid order = t.Table("sorted", ["sa", "lcp"], Enumerable.Range(0, n).Select(k => k.ToString()).ToList());
        TracedGrid rank = t.Table("rank", ["rank"], s.Select(ch => ch.ToString()).ToList());

        // The suffix array is given; its inverse, rank, says where each suffix stands in the order.
        t.Note("The suffix array lists the suffixes in sorted order; rank is its inverse");
        List<int> sa = SortedSuffixes(s);
        for (int k = 0; k < n; k++)
        {
            order.Set(Sa, k, sa[k]);
        }
        for (int k = 0; k < n; k++)
        {
            int i = order.Get(Sa, k);
            rank.Set(0, i, k);
        }

        List<int> lcp = LcpArray(text, order, rank, t);

        // Every substring is the beginning of a suffix; lcp[k] of those beginnings were already counted with the suffix before.
        int total = n * (n + 1) / 2;
        int repeated = lcp.Sum();
        t.Set("distinct substrings", total - repeated);
        t.Note($"{total} substrings counted at every place they start, less the {repeated} that lcp says " +
               $"the suffix before already began with: {total - repeated} distinct");
    }
}
