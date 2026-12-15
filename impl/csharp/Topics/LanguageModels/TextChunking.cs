// Chunking text for retrieval: cut a document into pieces small enough to index and retrieve one at
// a time, either every fixed number of tokens with an overlap, or at paragraph and sentence ends up to a
// size limit. A token here is a whitespace-separated word.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class TextChunking
{
    private const int Ends = 0, Fact = 1; // the two rows above the chunks

    /// <summary>The whitespace-separated words of a text.</summary>
    public static List<string> SplitWords(string text)
    {
        var found = new List<string>();
        string word = "";
        foreach (char ch in text)
        {
            if (ch != ' ')
            {
                word += ch;
            }
            else if (word != "")
            {
                found.Add(word);
                word = "";
            }
        }
        if (word != "")
        {
            found.Add(word);
        }
        return found;
    }

    /// <summary>
    /// Chunks of <paramref name="size"/> tokens, each starting size - overlap tokens after the one before.
    /// A chunk is returned as its first and last token. The last chunk may be shorter.
    /// </summary>
    public static List<(int First, int Last)> FixedChunks(TracedGrid table, int count, int size, int overlap)
    {
        var chunks = new List<(int First, int Last)>();
        int step = size - overlap;
        int start = 0;
        while (start < count)
        {
            int end = Math.Min(start + size, count) - 1;
            int row = table.AddRow($"fixed {chunks.Count + 1}");
            for (int k = start; k <= end; k++)
            {
                table.Set(row, k, k - start + 1); // the chunk takes one more token
            }
            chunks.Add((start, end));
            if (end == count - 1)
            {
                break;
            }
            start += step;
        }
        return chunks;
    }

    /// <summary>
    /// The best token to end a chunk on, among tokens start..reach.
    /// That is the last one that ends a paragraph; failing that, the last one that ends a sentence;
    /// failing that, <paramref name="reach"/> itself, which cuts a sentence in two.
    /// </summary>
    public static int LastBreak(List<bool> sentenceEnd, List<bool> paragraphEnd, int start, int reach)
    {
        if (reach == sentenceEnd.Count - 1)
        {
            return reach; // the rest of the document fits
        }
        for (int k = reach; k >= start; k--)
        {
            if (paragraphEnd[k])
            {
                return k;
            }
        }
        for (int k = reach; k >= start; k--)
        {
            if (sentenceEnd[k])
            {
                return k;
            }
        }
        return reach;
    }

    /// <summary>Chunks of at most <paramref name="limit"/> tokens that end at a paragraph or sentence end wherever one is in reach.</summary>
    public static List<(int First, int Last)> BoundaryChunks(TracedGrid table, List<bool> sentenceEnd, List<bool> paragraphEnd, int limit)
    {
        var chunks = new List<(int First, int Last)>();
        int count = sentenceEnd.Count;
        int start = 0;
        while (start < count)
        {
            int reach = Math.Min(start + limit, count) - 1;
            int row = table.AddRow($"boundary {chunks.Count + 1}");
            for (int k = start; k <= reach; k++)
            {
                table.Set(row, k, k - start + 1); // take as many tokens as the limit allows
            }
            int end = LastBreak(sentenceEnd, paragraphEnd, start, reach);
            for (int k = reach; k > end; k--)
            {
                table.Clear(row, k); // then give back the tokens after the break
            }
            chunks.Add((start, end));
            start = end + 1;
        }
        return chunks;
    }

    /// <summary>The first and last token of the first place the phrase's words occur in a row, or (-1, -1).</summary>
    public static (int First, int Last) FindPhrase(List<string> words, List<string> phrase)
    {
        for (int first = 0; first + phrase.Count <= words.Count; first++)
        {
            int matched = 0;
            while (matched < phrase.Count && words[first + matched] == phrase[matched])
            {
                matched++;
            }
            if (matched == phrase.Count && matched > 0)
            {
                return (first, first + matched - 1);
            }
        }
        return (-1, -1);
    }

    /// <summary>The first chunk that contains tokens first..last entirely, or -1 if every chunk misses some.</summary>
    public static int Holder(List<(int First, int Last)> chunks, int first, int last)
    {
        for (int c = 0; c < chunks.Count; c++)
        {
            if (chunks[c].First <= first && last <= chunks[c].Last)
            {
                return c;
            }
        }
        return -1;
    }

    /// <summary>Say which chunks hold the fact, whole or in part. The chunks' rows start at row <paramref name="top"/>.</summary>
    private static void Report(Tracer t, TracedGrid table, string method, int top, List<(int First, int Last)> chunks, (int First, int Last) fact)
    {
        if (fact.First < 0)
        {
            return;
        }
        int held = table.Cols - 1;
        for (int c = 0; c < chunks.Count; c++)
        {
            (int first, int last) = chunks[c];
            if (first <= fact.First && fact.Last <= last)
            {
                table.SetText(top + c, held, "all");
                table.Mark(top + c, held, "done");
            }
            else if (first <= fact.Last && fact.First <= last)
            {
                table.SetText(top + c, held, "part");
                table.Mark(top + c, held, "rejected");
            }
        }
        int whole = Holder(chunks, fact.First, fact.Last);
        if (whole >= 0)
        {
            t.Note($"The chunk {method} {whole + 1} holds the whole fact");
        }
        else
        {
            t.Note($"The fact is cut: no {method} chunk holds all of it");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var words = new List<string>();
        var paragraphEnd = new List<bool>();
        foreach (JsonElement paragraph in input.GetProperty("paragraphs").EnumerateArray())
        {
            foreach (string word in SplitWords(paragraph.GetString()!))
            {
                words.Add(word);
                paragraphEnd.Add(false);
            }
            if (words.Count > 0)
            {
                paragraphEnd[^1] = true;
            }
        }
        List<bool> sentenceEnd = words.Select(word => ".!?".Contains(word[^1])).ToList();
        (int First, int Last) fact = FindPhrase(words, SplitWords(input.GetProperty("fact").GetString()!));

        TracedGrid table = t.Table("chunks", ["ends", "fact"], [.. words, "fact held"]);
        t.Legend("target", "The fact");
        t.Legend("done", "Holds the whole fact");
        t.Legend("rejected", "Holds part of the fact");
        t.Set("tokens", words.Count);
        for (int k = 0; k < words.Count; k++)
        {
            if (paragraphEnd[k])
            {
                table.SetText(Ends, k, "P");
            }
            else if (sentenceEnd[k])
            {
                table.SetText(Ends, k, "S");
            }
        }
        if (fact.First >= 0)
        {
            for (int k = fact.First; k <= fact.Last; k++)
            {
                table.Mark(Fact, k, "target");
            }
        }

        int size = input.GetProperty("size").GetInt32();
        int overlap = input.GetProperty("overlap").GetInt32();
        t.Set("size", size);
        t.Set("overlap", overlap);
        List<(int First, int Last)> chunks = FixedChunks(table, words.Count, size, overlap);
        Report(t, table, "fixed", 2, chunks, fact);

        int limit = input.GetProperty("limit").GetInt32();
        t.Set("limit", limit);
        int top = table.Rows;
        chunks = BoundaryChunks(table, sentenceEnd, paragraphEnd, limit);
        Report(t, table, "boundary", top, chunks, fact);
    }
}
