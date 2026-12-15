// BM25: rank documents for a keyword query. A query word counts for more the rarer it is in the
// collection and the more often it occurs in the document, with less gain from each repeat, and
// occurrences in a long document count for less. A token here is a whitespace-separated word.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

/// <summary>
/// A small collection ready to be searched: for each document its length and how often each
/// query word occurs in it, in the table <c>counts</c>, and the scores as they are worked out.
/// </summary>
public sealed class Bm25
{
    private readonly Tracer _t;
    private readonly List<string> _documents;
    private readonly List<string> _words;
    private readonly double _k1;
    private readonly double _b;
    private readonly TracedGrid _counts;
    private double _averageLength = 1.0;
    private readonly List<double> _idf = [];

    public Bm25(Tracer t, List<string> documents, List<string> words, double k1, double b)
    {
        _t = t;
        _documents = documents;
        _words = words;
        _k1 = k1;
        _b = b;
        List<string> rows = documents.Select((document, d) => $"D{d + 1}: {document}").ToList();
        _counts = t.Table("counts", [.. rows, "documents with the word", "idf"], [.. words, "length"]);
        Scores = t.Table("scores", documents.Select((_, d) => $"D{d + 1}").ToList(), [.. words, "score", "rank"]);
    }

    public TracedGrid Scores { get; }

    /// <summary>The number to two decimal places without trailing zeros, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        long hundredths = (long)Math.Floor(Math.Abs(value) * 100.0 + 0.5);
        string text = (hundredths / 100).ToString();
        if (hundredths % 100 != 0)
        {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0)
            {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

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

    /// <summary>The different words of a list, in order of first appearance.</summary>
    public static List<string> Distinct(List<string> words)
    {
        var found = new List<string>();
        foreach (string word in words)
        {
            if (!found.Contains(word))
            {
                found.Add(word);
            }
        }
        return found;
    }

    /// <summary>How much one occurrence of a word is worth: large for a word few documents contain, near zero for one in all.</summary>
    public static double InverseDocumentFrequency(int documents, int containing) =>
        Fmath.Log(1.0 + (documents - containing + 0.5) / (containing + 0.5));

    /// <summary>One query word's part of one document's score.</summary>
    public static double TermScore(double idf, int frequency, int length, double averageLength, double k1, double b)
    {
        if (frequency == 0)
        {
            return 0.0;
        }
        double crowding = 1.0 - b + b * length / averageLength; // 1 for a document of average length
        return idf * frequency * (k1 + 1.0) / (frequency + k1 * crowding);
    }

    /// <summary>Count the document's tokens and how often each query word occurs among them.</summary>
    public void CountDocument(int d)
    {
        List<string> tokens = SplitWords(_documents[d]);
        for (int j = 0; j < _words.Count; j++)
        {
            int frequency = 0;
            foreach (string token in tokens)
            {
                if (token == _words[j])
                {
                    frequency++;
                }
            }
            _counts.Set(d, j, frequency);
        }
        _counts.Set(d, _words.Count, tokens.Count);
    }

    /// <summary>Work out the average document length and each query word's inverse document frequency.</summary>
    public void WeighWords()
    {
        int documents = _documents.Count;
        int total = 0;
        for (int d = 0; d < documents; d++)
        {
            total += _counts.Value(d, _words.Count);
        }
        if (total > 0)
        {
            _averageLength = (double)total / documents;
        }
        _t.Set("average length", Decimal(_averageLength));
        for (int j = 0; j < _words.Count; j++)
        {
            int containing = 0;
            for (int d = 0; d < documents; d++)
            {
                if (_counts.Get(d, j) > 0)
                {
                    containing++;
                }
            }
            _counts.Set(documents, j, containing);
            _idf.Add(InverseDocumentFrequency(documents, containing));
            _counts.SetReal(documents + 1, j, _idf[j]);
        }
    }

    /// <summary>The document's BM25 score: the sum of every query word's part.</summary>
    public double Score(int d)
    {
        int length = _counts.Get(d, _words.Count);
        double total = 0.0;
        for (int j = 0; j < _words.Count; j++)
        {
            int frequency = _counts.Get(d, j);
            double part = TermScore(_idf[j], frequency, length, _averageLength, _k1, _b);
            Scores.SetReal(d, j, part);
            total += part;
        }
        Scores.SetReal(d, _words.Count, total);
        return total;
    }

    /// <summary>The documents from highest score to lowest. Equal scores keep their original order.</summary>
    public static List<int> Ranking(List<double> scores)
    {
        var order = new List<int>();
        for (int d = 0; d < scores.Count; d++)
        {
            int place = order.Count;
            while (place > 0 && scores[d] > scores[order[place - 1]])
            {
                place--;
            }
            order.Insert(place, d);
        }
        return order;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> documents = input.GetProperty("documents").EnumerateArray().Select(document => document.GetString()!).ToList();
        string query = input.GetProperty("query").GetString()!;
        List<string> words = Distinct(SplitWords(query));
        double k1 = input.GetProperty("k1").GetDouble();
        double b = input.GetProperty("b").GetDouble();
        t.Legend("path", "Best match");
        t.Set("query", query);
        t.Set("k1", Decimal(k1));
        t.Set("b", Decimal(b));
        var index = new Bm25(t, documents, words, k1, b);
        for (int d = 0; d < documents.Count; d++)
        {
            index.CountDocument(d);
        }
        index.WeighWords();
        var scores = new List<double>();
        for (int d = 0; d < documents.Count; d++)
        {
            scores.Add(index.Score(d));
        }
        List<int> order = Ranking(scores);
        for (int rank = 0; rank < order.Count; rank++)
        {
            index.Scores.Set(order[rank], words.Count + 1, rank + 1);
        }
        if (order.Count > 0)
        {
            index.Scores.Mark(order[0], words.Count, "path");
            index.Scores.Mark(order[0], words.Count + 1, "path");
            t.Set("best", $"D{order[0] + 1}");
        }
    }
}
