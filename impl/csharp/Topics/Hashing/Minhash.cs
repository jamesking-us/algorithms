// MinHash: estimate how alike two documents are from a short signature of each. For every
// hash function a signature keeps the smallest hash of the document's shingles, and two
// documents agree on it with probability equal to their Jaccard similarity.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>Signatures of several documents: column d of the table is the signature of document d.</summary>
public sealed class Minhash
{
    /// <summary>Hash values run from 0 to 1008.</summary>
    public const long Prime = 1009;
    private const string Names = "ABCDEFGH";

    private readonly Tracer _t;
    private readonly int _width;
    private readonly int _hashes;
    private readonly List<TracedText> _texts = [];
    private readonly TracedGrid _signatures;

    public Minhash(Tracer t, IReadOnlyList<string> documents, int width, int hashes)
    {
        _t = t;
        _width = width;
        _hashes = hashes;
        for (int d = 0; d < documents.Count; d++)
        {
            _texts.Add(t.Text($"document {Names[d]}", documents[d]));
        }
        var rows = Enumerable.Range(0, hashes).Select(row => $"h{row + 1}").ToList();
        var columns = Enumerable.Range(0, documents.Count).Select(d => Names[d].ToString()).ToList();
        _signatures = t.Table("signatures", rows, columns);
        t.Legend("done", "Agree");
        t.Legend("rejected", "Differ");
    }

    /// <summary>A distinct number for every shingle: its characters as digits in base 128.</summary>
    public static long ShingleCode(string text)
    {
        long code = 0;
        foreach (char letter in text)
        {
            code = code * 128 + letter;
        }
        return code;
    }

    /// <summary>Hash function number <c>row</c>: (a * code + b) mod 1009, with a and b fixed by a formula.</summary>
    public static int HashValue(int row, long code)
    {
        long a = 211 * (row + 1) % Prime;
        long b = (97 * (row + 1) + 13) % Prime;
        return (int)((a * code + b) % Prime);
    }

    /// <summary>Every run of <c>width</c> consecutive characters, each once, in order of first appearance.</summary>
    public static List<string> ShingleSet(string text, int width)
    {
        var found = new List<string>();
        for (int start = 0; start + width <= text.Length; start++)
        {
            string shingle = text.Substring(start, width);
            if (!found.Contains(shingle))
            {
                found.Add(shingle);
            }
        }
        return found;
    }

    /// <summary>The exact Jaccard similarity of two documents' shingle sets, as (shared, together).</summary>
    public static (int Shared, int Together) Jaccard(string first, string second, int width)
    {
        List<string> a = ShingleSet(first, width);
        List<string> b = ShingleSet(second, width);
        int shared = a.Count(b.Contains);
        return (shared, a.Count + b.Count - shared);
    }

    /// <summary>numerator / denominator as a whole percentage, rounded half up, in integer arithmetic.</summary>
    public static int Percent(int numerator, int denominator) => (200 * numerator + denominator) / (2 * denominator);

    /// <summary>Fill column d: for each hash function, the smallest hash over the document's shingles.</summary>
    public void Sign(int d)
    {
        TracedText text = _texts[d];
        for (int start = 0; start < text.Length - _width + 1; start++)
        {
            text.Range("shingle", start, start + _width - 1);
            string shingle = text.ToString().Substring(start, _width);
            var hashes = Enumerable.Range(0, _hashes).Select(row => HashValue(row, ShingleCode(shingle))).ToList();
            _t.Set("hashes", $"\"{shingle}\": " + string.Join(", ", hashes));
            for (int row = 0; row < _hashes; row++)
            {
                if (start == 0)
                {
                    _signatures.Set(row, d, hashes[row]);
                }
                else if (hashes[row] < _signatures.Get(row, d))
                {
                    _signatures.Set(row, d, hashes[row]);
                }
            }
        }
        text.Range("shingle", 1, 0);
    }

    /// <summary>In how many rows the two signatures agree. Marks each pair of cells.</summary>
    public int Compare(int first, int second)
    {
        int agree = 0;
        for (int row = 0; row < _hashes; row++)
        {
            int left = _signatures.Get(row, first);
            int right = _signatures.Get(row, second);
            string state = left == right ? "done" : "rejected";
            _signatures.Mark(row, first, state);
            _signatures.Mark(row, second, state);
            if (left == right)
            {
                agree++;
            }
        }
        return agree;
    }

    public void ClearMarks(int first, int second)
    {
        for (int row = 0; row < _hashes; row++)
        {
            _signatures.Mark(row, first, "idle");
            _signatures.Mark(row, second, "idle");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> documents = input.GetProperty("documents").EnumerateArray().Select(d => d.GetString()!).ToList();
        int width = input.GetProperty("shingle").GetInt32();
        int hashes = input.GetProperty("hashes").GetInt32();
        var minhash = new Minhash(t, documents, width, hashes);
        for (int d = 0; d < documents.Count; d++)
        {
            minhash.Sign(d);
        }
        (int First, int Second)? previous = null;
        for (int first = 0; first < documents.Count; first++)
        {
            for (int second = first + 1; second < documents.Count; second++)
            {
                if (previous is { } last)
                {
                    minhash.ClearMarks(last.First, last.Second);
                }
                int agree = minhash.Compare(first, second);
                var (shared, together) = Jaccard(documents[first], documents[second], width);
                string pair = $"{Names[first]} and {Names[second]}";
                string estimate = $"{agree}/{hashes} = {Percent(agree, hashes)}%";
                string truth = $"{shared}/{together} = {Percent(shared, together)}%";
                t.Set(pair, $"estimate {estimate}, true {truth}");
                t.Note($"{pair}: the signatures agree in {estimate} of rows; the shingle sets share {truth}");
                previous = (first, second);
            }
        }
    }
}
