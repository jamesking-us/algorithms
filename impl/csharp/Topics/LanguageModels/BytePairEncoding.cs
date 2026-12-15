// Byte-pair encoding: build a vocabulary by merging the most frequent pair of neighbouring symbols, over and over, then split new text with the same merges.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class BytePairEncoding
{
    private const int Left = 0, Right = 1, Count = 2; // the rows of the pair table: one column for each pair
    private const int Token = 0, FromLeft = 1, FromRight = 2; // the rows of the vocabulary: one column for each token id
    public const int Unknown = -1; // the id of a symbol the vocabulary does not have

    /// <summary>A table of short texts that rewrites only the cells whose content changes.</summary>
    public sealed class Sheet(TracedGrid table)
    {
        private readonly string[,] _shown = new string[table.Rows, table.Cols];

        public TracedGrid Table { get; } = table;

        public void Write(int r, int c, string text)
        {
            if ((_shown[r, c] ?? "") == text)
            {
                return;
            }
            _shown[r, c] = text;
            if (text == "")
            {
                Table.Clear(r, c);
            }
            else
            {
                Table.SetText(r, c, text);
            }
        }

        /// <summary>Show `symbols` from the left of row `r` and empty the cells after them.</summary>
        public void WriteRow(int r, List<string> symbols)
        {
            for (int c = 0; c < Table.Cols; c++)
            {
                Write(r, c, c < symbols.Count ? symbols[c] : "");
            }
        }
    }

    /// <summary>The words of a text: the stretches between spaces.</summary>
    public static List<string> SplitWords(string text) =>
        text.Split(' ', StringSplitOptions.RemoveEmptyEntries).ToList();

    /// <summary>A word as its characters, each a symbol of its own.</summary>
    public static List<string> Characters(string word) => word.Select(ch => ch.ToString()).ToList();

    /// <summary>
    /// Every pair of neighbouring symbols and how often it occurs in the corpus, in the order the pairs are first met.
    /// A word that occurs `counts[w]` times adds that much for each place the pair occurs in it.
    /// </summary>
    public static (List<(string Left, string Right)> Pairs, List<int> Totals) CountPairs(List<List<string>> words,
        List<int> counts)
    {
        var pairs = new List<(string Left, string Right)>();
        var totals = new List<int>();
        for (int w = 0; w < words.Count; w++)
        {
            List<string> symbols = words[w];
            for (int i = 0; i + 1 < symbols.Count; i++)
            {
                var pair = (symbols[i], symbols[i + 1]);
                if (!pairs.Contains(pair))
                {
                    pairs.Add(pair);
                    totals.Add(0);
                }
                totals[pairs.IndexOf(pair)] += counts[w];
            }
        }
        return (pairs, totals);
    }

    /// <summary>Replace each `left` followed by `right` with the one symbol `left + right`, scanning from the left.</summary>
    public static List<string> Merge(List<string> symbols, string left, string right)
    {
        var merged = new List<string>();
        int i = 0;
        while (i < symbols.Count)
        {
            if (i + 1 < symbols.Count && symbols[i] == left && symbols[i + 1] == right)
            {
                merged.Add(left + right);
                i += 2;
            }
            else
            {
                merged.Add(symbols[i]);
                i += 1;
            }
        }
        return merged;
    }

    /// <summary>
    /// Merge the most frequent pair, at most `limit` times. Returns the merges in the order they were made.
    /// `words` holds each distinct word as its list of symbols and is rewritten in place; every merge
    /// adds its new symbol to `tokens`, so a token's id is its place in that list.
    /// </summary>
    public static List<(string Left, string Right)> Train(List<List<string>> words, List<int> counts, int limit,
        List<string> tokens, Sheet wordSheet, Sheet pairSheet, TracedGrid vocabulary, Tracer t)
    {
        var merges = new List<(string Left, string Right)>();
        while (merges.Count < limit)
        {
            var (pairs, totals) = CountPairs(words, counts);
            for (int k = 0; k < pairSheet.Table.Cols; k++)
            {
                pairSheet.Write(Left, k, k < pairs.Count ? pairs[k].Left : "");
                pairSheet.Write(Right, k, k < pairs.Count ? pairs[k].Right : "");
                pairSheet.Write(Count, k, k < pairs.Count ? totals[k].ToString() : "");
            }
            if (pairs.Count == 0)
            {
                t.Note("Every word is one token: there is no pair left to merge");
                break;
            }
            int best = 0; // the most frequent pair; of several equally frequent, the one met first
            for (int k = 1; k < pairs.Count; k++)
            {
                if (totals[k] > totals[best])
                {
                    best = k;
                }
            }
            var (left, right) = pairs[best];
            pairSheet.Table.Mark(Count, best, "pivot");
            merges.Add((left, right));
            t.Set("merges", merges.Count);
            int token = tokens.Count;
            tokens.Add(left + right);
            vocabulary.SetText(Token, token, left + right);
            vocabulary.SetText(FromLeft, token, left);
            vocabulary.SetText(FromRight, token, right);
            for (int w = 0; w < words.Count; w++)
            {
                words[w] = Merge(words[w], left, right);
                wordSheet.WriteRow(w, words[w]);
            }
            pairSheet.Table.Mark(Count, best, "idle");
        }
        return merges;
    }

    /// <summary>
    /// Split each word into characters, then apply the merges in the order they were learned. Returns the token ids.
    /// `base` is the number of single characters in the vocabulary, so merge m made token `base + m`.
    /// </summary>
    public static List<int> Encode(List<string> text, List<(string Left, string Right)> merges, List<string> tokens,
        int @base, Sheet sheet, TracedGrid vocabulary, TracedList ids, Tracer t)
    {
        List<List<string>> words = text.Select(Characters).ToList();
        for (int w = 0; w < words.Count; w++)
        {
            sheet.WriteRow(w, words[w]);
        }
        for (int m = 0; m < merges.Count; m++)
        {
            var (left, right) = merges[m];
            vocabulary.Mark(Token, @base + m, "active");
            bool used = false;
            for (int w = 0; w < words.Count; w++)
            {
                List<string> merged = Merge(words[w], left, right);
                if (merged.Count < words[w].Count)
                {
                    used = true;
                    words[w] = merged;
                    sheet.WriteRow(w, merged);
                }
            }
            vocabulary.Mark(Token, @base + m, used ? "visited" : "idle");
        }
        var encoded = new List<int>();
        for (int w = 0; w < words.Count; w++)
        {
            for (int c = 0; c < words[w].Count; c++)
            {
                int token = tokens.IndexOf(words[w][c]); // -1, which is Unknown, if it is not there
                if (token == Unknown)
                {
                    sheet.Table.Mark(w, c, "rejected"); // a character the training text never had
                }
                ids.Append(token);
                encoded.Add(token);
            }
            t.Note(text[w] + " = " + string.Join(" + ", words[w]));
        }
        return encoded;
    }

    /// <summary>The labels 1, 2, ... (or 0, 1, ... if `first` is 0) for the columns of a table.</summary>
    private static List<string> Numbered(int count, int first = 1) =>
        Enumerable.Range(first, count).Select(k => k.ToString()).ToList();

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Most frequent pair");
        t.Legend("active", "Merge being applied");
        t.Legend("visited", "Merge used");
        t.Legend("rejected", "Not in the vocabulary");
        // The corpus as its distinct words, each with the number of times it occurs.
        var distinct = new List<string>();
        var counts = new List<int>();
        foreach (string word in SplitWords(input.GetProperty("corpus").GetString()!))
        {
            if (!distinct.Contains(word))
            {
                distinct.Add(word);
                counts.Add(0);
            }
            counts[distinct.IndexOf(word)] += 1;
        }
        List<List<string>> words = distinct.Select(Characters).ToList();
        int limit = input.GetProperty("merges").GetInt32();

        // The vocabulary starts as the single characters, in the order they first appear.
        var tokens = new List<string>();
        foreach (List<string> symbols in words)
        {
            foreach (string ch in symbols)
            {
                if (!tokens.Contains(ch))
                {
                    tokens.Add(ch);
                }
            }
        }
        int @base = tokens.Count;

        int longest = distinct.Max(word => word.Length);
        int places = 0; // the number of neighbouring pairs in the corpus: no round can have more different pairs
        foreach (string word in distinct)
        {
            places += word.Length - 1;
        }
        TracedGrid wordTable = t.Table("words", distinct.Select((word, w) => word + " x" + counts[w]).ToList(),
            Numbered(longest));
        TracedGrid pairTable = t.Table("pair counts", ["left", "right", "count"], Numbered(Math.Max(1, places)));
        TracedGrid vocabulary = t.Table("vocabulary", ["token", "left", "right"], Numbered(@base + limit, 0));
        var wordSheet = new Sheet(wordTable);
        for (int w = 0; w < words.Count; w++)
        {
            wordSheet.WriteRow(w, words[w]);
        }
        for (int k = 0; k < @base; k++)
        {
            vocabulary.SetText(Token, k, tokens[k]);
        }
        List<(string Left, string Right)> merges =
            Train(words, counts, limit, tokens, wordSheet, new Sheet(pairTable), vocabulary, t);
        t.Note($"Training is over: {@base} characters and {merges.Count} merges make {tokens.Count} tokens");

        List<string> text = SplitWords(input.GetProperty("encode").GetString()!);
        if (text.Count == 0)
        {
            return;
        }
        TracedGrid encoding = t.Table("encoding", text, Numbered(text.Max(word => word.Length)));
        TracedList ids = t.List("token ids");
        Encode(text, merges, tokens, @base, new Sheet(encoding), vocabulary, ids, t);
    }
}
