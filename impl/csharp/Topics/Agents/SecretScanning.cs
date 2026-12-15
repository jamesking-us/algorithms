// Secret scanning by entropy: split each line into tokens and look for the ones that could be a key or a
// password. Two rules flag a token: it starts with a prefix that known kinds of key carry, or it is long
// and its characters are spread so evenly (high Shannon entropy per character) that it looks random.
// English words and identifiers repeat a few letters; random keys do not.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class SecretScanning
{
    private const double Ln2 = 0.6931471805599453;
    private const string Separators = " \t=:,;\"'()[]{}<>"; // what ends a token
    private const int LengthColumn = 0; // the columns of the table
    private const int DistinctColumn = 1;
    private const int EntropyColumn = 2;
    private const int PrefixColumn = 3;
    private const int FlaggedColumn = 4;

    /// <summary>Shannon entropy in bits per character: the sum over the distinct characters of
    /// -p * log2(p), where p is the share of the token's characters that are that one.</summary>
    public static double Entropy(string token)
    {
        var counts = new int[128];
        foreach (char ch in token)
        {
            counts[ch]++;
        }
        double bits = 0.0;
        for (int code = 0; code < 128; code++)
        {
            if (counts[code] > 0)
            {
                double p = (double)counts[code] / token.Length;
                bits -= p * (Fmath.Log(p) / Ln2);
            }
        }
        return bits;
    }

    /// <summary>How many different characters the token uses.</summary>
    public static int Distinct(string token)
    {
        var seen = new bool[128];
        int count = 0;
        foreach (char ch in token)
        {
            if (!seen[ch])
            {
                seen[ch] = true;
                count++;
            }
        }
        return count;
    }

    /// <summary>The tokens of a line as (start, end) positions, end exclusive.</summary>
    public static List<(int Start, int End)> Tokens(string line)
    {
        var found = new List<(int Start, int End)>();
        int start = -1;
        for (int i = 0; i <= line.Length; i++)
        {
            if (i < line.Length && !Separators.Contains(line[i]))
            {
                if (start < 0)
                {
                    start = i;
                }
            }
            else if (start >= 0)
            {
                found.Add((start, i));
                start = -1;
            }
        }
        return found;
    }

    public sealed class Scanner(string firstLine, IReadOnlyList<string> prefixes, int minLength, double threshold,
        Tracer t)
    {
        // minLength: shorter tokens are not looked at. threshold: bits per character at which a long token
        // is flagged.
        private readonly TracedText _view = t.Text("line", firstLine);
        private readonly TracedGrid _table = t.Table("candidates", [], ["length", "distinct", "entropy", "prefix", "flagged"]);
        private readonly List<string> _flagged = [];

        public int Flagged => _flagged.Count;

        /// <summary>Show the line, step through its tokens, and judge each one long enough to be a
        /// secret.</summary>
        public void ScanLine(int number, string line)
        {
            t.Set("line number", number);
            if (number > 1)
            {
                _view.Splice(0, _view.Length, line);
            }
            foreach (var (start, end) in Tokens(line))
            {
                string token = line[start..end];
                _view.Range("token", start, end - 1);
                if (token.Length < minLength)
                {
                    continue;
                }
                int row = _table.AddRow(token.Length <= 10 ? token : token[..8] + "..");
                double bits = Entropy(token);
                _table.Set(row, LengthColumn, token.Length);
                _table.Set(row, DistinctColumn, Distinct(token));
                _table.SetReal(row, EntropyColumn, bits);
                string reason = Judge(token, bits);
                _table.SetText(row, PrefixColumn, reason == "prefix" ? "yes" : "no");
                if (reason == "pass")
                {
                    _table.SetText(row, FlaggedColumn, "no");
                    _table.Mark(row, FlaggedColumn, "done");
                }
                else
                {
                    _table.SetText(row, FlaggedColumn, "yes");
                    _table.Mark(row, FlaggedColumn, "rejected");
                    for (int i = start; i < end; i++)
                    {
                        _view.Mark(i, "rejected");
                    }
                    _flagged.Add(token);
                    t.Set("flagged", _flagged.Count);
                }
            }
            _view.Range("token", 0, -1);
        }

        /// <summary>Why the token is flagged ("prefix" or "entropy"), or "pass".</summary>
        public string Judge(string token, double bits)
        {
            foreach (string prefix in prefixes)
            {
                if (token.StartsWith(prefix, StringComparison.Ordinal))
                {
                    return "prefix";
                }
            }
            if (bits >= threshold)
            {
                return "entropy";
            }
            return "pass";
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Flagged");
        t.Legend("done", "Passed");
        var lines = input.GetProperty("lines").EnumerateArray().Select(x => x.GetString()!).ToList();
        var prefixes = input.GetProperty("prefixes").EnumerateArray().Select(x => x.GetString()!).ToList();
        var scanner = new Scanner(lines[0], prefixes, input.GetProperty("min_length").GetInt32(),
            input.GetProperty("threshold").GetDouble(), t);
        t.Set("flagged", 0);
        for (int number = 0; number < lines.Count; number++)
        {
            scanner.ScanLine(number + 1, lines[number]);
        }
        int count = scanner.Flagged;
        if (count == 0)
        {
            t.Note("Nothing is flagged: the commit goes through");
        }
        else if (count == 1)
        {
            t.Note("1 token is flagged: the commit is stopped until someone looks at it");
        }
        else
        {
            t.Note($"{count} tokens are flagged: the commit is stopped until someone looks at them");
        }
    }
}
