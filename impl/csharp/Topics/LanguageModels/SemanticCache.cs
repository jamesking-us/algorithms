// Semantic cache: keep the answers to earlier questions, and answer a new question from the cache when
// it is close enough in meaning to a stored one. Closeness is the cosine similarity of the two questions'
// embedding vectors, compared with a threshold; an entry can also expire after a time to live. Here an
// embedding is a plain count of the question's words, and the model is a lookup table: each scripted
// request carries the answer a call would return at that moment. The cache logic is the real mechanism.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class SemanticCache
{
    private const int Never = -1; // an entry with no time to live does not expire

    /// <summary>The words of a text, separated by spaces.</summary>
    public static List<string> SplitWords(string text)
    {
        var words = new List<string>();
        string word = "";
        foreach (char ch in text)
        {
            if (ch == ' ')
            {
                if (word != "")
                {
                    words.Add(word);
                }
                word = "";
            }
            else
            {
                word += ch;
            }
        }
        if (word != "")
        {
            words.Add(word);
        }
        return words;
    }

    /// <summary>A bag-of-words embedding: one dimension per word ever seen, holding how often the word
    /// occurs in the question. A stand-in for a model's embedding, which would also place different
    /// words with the same meaning close together.</summary>
    public static List<int> Embed(string question, List<string> vocabulary)
    {
        var vector = new List<int>(new int[vocabulary.Count]);
        foreach (string word in SplitWords(question))
        {
            if (!vocabulary.Contains(word))
            {
                vocabulary.Add(word);
                vector.Add(0);
            }
            vector[vocabulary.IndexOf(word)]++;
        }
        return vector;
    }

    /// <summary>The dot product. A vector made when fewer words were known is shorter: its missing
    /// entries are 0.</summary>
    public static long Dot(IReadOnlyList<int> a, IReadOnlyList<int> b)
    {
        long total = 0;
        for (int k = 0; k < Math.Min(a.Count, b.Count); k++)
        {
            total += (long)a[k] * b[k];
        }
        return total;
    }

    /// <summary>The cosine of the angle between two count vectors as a whole percentage, rounded down:
    /// the largest p with (p / 100)^2 * |a|^2 * |b|^2 &lt;= (a . b)^2. Whole numbers only, so no rounding
    /// differences.</summary>
    public static int Similarity(IReadOnlyList<int> a, IReadOnlyList<int> b)
    {
        long product = Dot(a, b);
        long lengths = Dot(a, a) * Dot(b, b);
        if (lengths == 0)
        {
            return 0;
        }
        int percent = 0;
        while (percent < 100 && (percent + 1) * (percent + 1) * lengths <= 10000 * product * product)
        {
            percent++;
        }
        return percent;
    }

    /// <summary>Is the question at a smaller angle to vector a than to vector b? Compares the two squared
    /// cosines by cross-multiplying, so that nothing is rounded. The question's own length is on both
    /// sides. Both vectors share a word with the question, so neither is empty.</summary>
    public static bool Closer(IReadOnlyList<int> question, IReadOnlyList<int> a, IReadOnlyList<int> b)
    {
        long dotA = Dot(question, a);
        long dotB = Dot(question, b);
        return dotA * dotA * Dot(b, b) > dotB * dotB * Dot(a, a);
    }

    /// <summary>Stored questions with their vectors and answers. Entry k was stored by request k + 1 and
    /// has column k of the table.</summary>
    public sealed class Cache(int threshold, int ttl, TracedGrid table)
    {
        public List<int> Columns { get; } = []; // the table column of each entry
        public List<List<int>> Vectors { get; } = [];
        public List<string> Answers { get; } = [];
        private readonly List<int> _expires = [];

        /// <summary>Compare the question with every live entry. Return the entry that is most similar,
        /// if its similarity reaches the threshold, else -1. Of two equally similar the older wins.</summary>
        public int Lookup(int row, List<int> vector, int now)
        {
            int best = -1;
            for (int k = 0; k < Vectors.Count; k++)
            {
                if (_expires[k] != Never && _expires[k] <= now)
                {
                    table.SetText(row, Columns[k], "old");
                    table.Mark(row, Columns[k], "frontier");
                    continue;
                }
                table.Set(row, Columns[k], Similarity(vector, Vectors[k]));
                if (Dot(vector, Vectors[k]) == 0)
                {
                    continue; // no word in common: never a match, whatever the threshold
                }
                if (best < 0 || Closer(vector, Vectors[k], Vectors[best]))
                {
                    best = k;
                }
            }
            if (best >= 0 && Similarity(vector, Vectors[best]) >= threshold)
            {
                return best;
            }
            return -1;
        }

        public void Store(int column, List<int> vector, string answer, int now)
        {
            Columns.Add(column);
            Vectors.Add(vector);
            Answers.Add(answer);
            _expires.Add(ttl > 0 ? now + ttl : Never);
        }
    }

    /// <summary>Answer every request, from the cache where it allows. Return how many calls reached the
    /// model, how many were saved, and how many of the saved ones served a wrong answer.</summary>
    private static (int Calls, int Saved, int Wrong) Serve(JsonElement[] requests, int threshold, int ttl,
        TracedGrid table, Tracer t)
    {
        var cache = new Cache(threshold, ttl, table);
        var vocabulary = new List<string>();
        int served = requests.Length; // the column that says where each answer came from
        int calls = 0;
        int saved = 0;
        int wrong = 0;
        for (int i = 0; i < requests.Length; i++)
        {
            string question = requests[i].GetProperty("question").GetString()!;
            string fresh = requests[i].GetProperty("answer").GetString()!; // what the model stand-in says if it is called now
            int now = requests[i].GetProperty("at").GetInt32();
            t.Set("minute", now);
            List<int> vector = Embed(question, vocabulary);
            int hit = cache.Lookup(i, vector, now);
            if (hit < 0)
            {
                calls++;
                cache.Store(i, vector, fresh, now);
                table.SetText(i, served, "call");
                table.Mark(i, served, "active");
                t.Set("model calls", calls);
                continue;
            }
            saved++;
            int column = cache.Columns[hit];
            table.SetText(i, served, $"#{column + 1}");
            t.Set("calls saved", saved);
            if (cache.Answers[hit] == fresh)
            {
                table.Mark(i, column, "done");
                table.Mark(i, served, "done");
                if (saved == 1)
                {
                    t.Note($"\"{question}\" is {Similarity(vector, cache.Vectors[hit])}% similar to stored question "
                        + $"{column + 1}, at or above the threshold of {threshold}%: its answer is served and the "
                        + "model is not called");
                }
            }
            else
            {
                wrong++;
                table.Mark(i, column, "target");
                table.Mark(i, served, "target");
                t.Set("wrong answers served", wrong);
                t.Note($"\"{question}\" is served the answer stored for question {column + 1}, \"{cache.Answers[hit]}\". "
                    + $"A call would have said \"{fresh}\"");
            }
        }
        return (calls, saved, wrong);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Model called, answer stored");
        t.Legend("done", "Served from the cache");
        t.Legend("target", "Wrong answer served from the cache");
        t.Legend("frontier", "Expired entry");
        JsonElement[] requests = input.GetProperty("requests").EnumerateArray().ToArray();
        int threshold = input.GetProperty("threshold").GetInt32();
        int ttl = input.GetProperty("ttl").GetInt32();
        int count = requests.Length;
        string[] rows = requests.Select((r, i) => $"{i + 1} {r.GetProperty("question").GetString()}").ToArray();
        string[] cols = Enumerable.Range(1, count).Select(i => i.ToString()).Append("answer from").ToArray();
        TracedGrid table = t.Table("similarity", rows, cols);
        t.Note("Row i is request i. Column j holds its similarity, in percent, to the question stored by request j, "
            + "if that request reached the model and its answer was stored");
        t.Set("threshold (%)", threshold);
        if (ttl > 0)
        {
            t.Set("time to live (minutes)", ttl);
        }
        t.Set("model calls", 0);
        t.Set("calls saved", 0);
        t.Set("wrong answers served", 0);
        var (calls, saved, wrong) = Serve(requests, threshold, ttl, table, t);
        if (saved == 0)
        {
            t.Note($"Nothing reaches {threshold}%: all {calls} requests go to the model and the cache saves nothing");
        }
        else
        {
            t.Note($"{calls} of {count} requests reached the model and {saved} were answered from the cache, {wrong} of "
                + "them wrongly");
        }
    }
}
