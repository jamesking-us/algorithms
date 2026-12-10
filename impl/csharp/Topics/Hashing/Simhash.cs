// SimHash: a short fingerprint of a document in which similar documents get fingerprints that
// differ in few bits. Every word votes on every bit, by its hash and its weight, and the sign of
// each total is the bit.
using System.Text;
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// Fingerprints of several documents. Each has two rows in the table: the running total
/// for every bit, and the fingerprint read off from the signs. Column c is bit bits - 1 - c,
/// so a row reads like the binary number.
/// </summary>
public sealed class Simhash
{
    private const string Names = "ABCDEFGH";

    private readonly Tracer _t;
    private readonly int _bits;
    private readonly List<TracedText> _texts = [];
    private readonly TracedGrid _table;

    public Simhash(Tracer t, IReadOnlyList<string> documents, int bits)
    {
        _t = t;
        _bits = bits;
        for (int d = 0; d < documents.Count; d++)
        {
            _texts.Add(t.Text($"document {Names[d]}", documents[d]));
        }
        var rows = new List<string>();
        for (int d = 0; d < documents.Count; d++)
        {
            rows.Add($"{Names[d]} totals");
            rows.Add($"{Names[d]}");
        }
        var columns = new List<string>();
        for (int bit = bits - 1; bit >= 0; bit--)
        {
            columns.Add(bit.ToString());
        }
        _table = t.Table("bits", rows, columns);
        t.Legend("rejected", "Differ");
    }

    /// <summary>A number computed from every letter of the word.</summary>
    public static long HashOf(string word)
    {
        long h = 0;
        foreach (char letter in word)
        {
            h = (h * 31 + letter) & 0x7FFFFFFF; // keep 31 bits: the same in every language
        }
        return h;
    }

    /// <summary>The word's hash cut to <c>bits</c> bits: the top bits after multiplying by a constant to mix the letters.</summary>
    public static int WordHash(string word, int bits)
    {
        long mixed = HashOf(word) * 2654435761L % 4294967296L;
        return (int)(mixed >> (32 - bits));
    }

    /// <summary>x written in <c>width</c> binary digits.</summary>
    private static string Binary(int x, int width)
    {
        var digits = new StringBuilder();
        for (int k = width - 1; k >= 0; k--)
        {
            digits.Append(((x >> k) & 1) == 1 ? '1' : '0');
        }
        return digits.ToString();
    }

    /// <summary>Each different word of the document, where it first appears, and how often it appears: its weight.</summary>
    public static List<(string Word, int Start, int Weight)> Features(string document)
    {
        var found = new List<(string Word, int Start, int Weight)>();
        int start = 0;
        foreach (string word in document.Split(' '))
        {
            if (word != "")
            {
                bool seen = false;
                for (int k = 0; k < found.Count; k++)
                {
                    if (found[k].Word == word)
                    {
                        found[k] = (word, found[k].Start, found[k].Weight + 1);
                        seen = true;
                    }
                }
                if (!seen)
                {
                    found.Add((word, start, 1));
                }
            }
            start += word.Length + 1;
        }
        return found;
    }

    /// <summary>Add up the words' votes on every bit, then keep the bits whose total is positive.</summary>
    public int Fingerprint(int d)
    {
        TracedText text = _texts[d];
        int totals = 2 * d;
        bool first = true;
        foreach ((string word, int start, int weight) in Features(text.ToString()))
        {
            text.Range("word", start, start + word.Length - 1);
            int h = WordHash(word, _bits);
            _t.Set("hash", $"{word}: {Binary(h, _bits)}, weight {weight}");
            for (int c = 0; c < _bits; c++)
            {
                int vote = ((h >> (_bits - 1 - c)) & 1) == 1 ? weight : -weight;
                if (first)
                {
                    _table.Set(totals, c, vote);
                }
                else
                {
                    _table.Set(totals, c, _table.Value(totals, c) + vote);
                }
            }
            first = false;
        }
        text.Range("word", 1, 0);
        _t.Set("hash", null);
        int fingerprint = 0;
        for (int c = 0; c < _bits; c++)
        {
            int bit = _table.Value(totals, c) > 0 ? 1 : 0;
            _table.Set(totals + 1, c, bit);
            fingerprint = fingerprint * 2 + bit;
        }
        _t.Set($"{Names[d]}", Binary(fingerprint, _bits));
        return fingerprint;
    }

    /// <summary>The Hamming distance: in how many bits the two fingerprints differ. Marks those bits.</summary>
    public int Distance(int first, int second)
    {
        int differ = 0;
        for (int c = 0; c < _bits; c++)
        {
            int a = _table.Get(2 * first + 1, c);
            int b = _table.Get(2 * second + 1, c);
            if (a != b)
            {
                _table.Mark(2 * first + 1, c, "rejected");
                _table.Mark(2 * second + 1, c, "rejected");
                differ++;
            }
        }
        return differ;
    }

    public void ClearMarks(int first, int second)
    {
        for (int c = 0; c < _bits; c++)
        {
            if (_table.Value(2 * first + 1, c) != _table.Value(2 * second + 1, c))
            {
                _table.Mark(2 * first + 1, c, "idle");
                _table.Mark(2 * second + 1, c, "idle");
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var documents = input.GetProperty("documents").EnumerateArray().Select(d => d.GetString()!).ToList();
        int bits = input.GetProperty("bits").GetInt32();
        var simhash = new Simhash(t, documents, bits);
        for (int d = 0; d < documents.Count; d++)
        {
            simhash.Fingerprint(d);
        }
        (int First, int Second)? previous = null;
        for (int first = 0; first < documents.Count; first++)
        {
            for (int second = first + 1; second < documents.Count; second++)
            {
                if (previous is (int a, int b))
                {
                    simhash.ClearMarks(a, b);
                }
                int differ = simhash.Distance(first, second);
                string pair = $"{Names[first]} and {Names[second]}";
                t.Set(pair, $"{differ} of {bits} bits differ");
                t.Note($"{pair}: the fingerprints differ in {differ} of {bits} bits");
                previous = (first, second);
            }
        }
    }
}
