// Tamper-evident audit log: every record stores the hash of the record before it, and its own hash covers
// that stored hash together with its content. Changing an old record changes its hash, which breaks the
// link from the next record, so checking the chain from the start finds the first record that cannot be
// trusted. The last hash, kept somewhere the log's writer cannot reach, vouches for the whole log.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class HashChainAuditLog
{
    private const int Previous = 0; // the columns of the log
    private const int Content = 1;
    private const int Hash = 2;
    private const uint Genesis = 0; // what the first record stores as its previous hash
    private static readonly int[] Columns = [Previous, Content, Hash];

    /// <summary>32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32
    /// bits.</summary>
    public static uint Fnv1a(string text)
    {
        uint h = 2166136261;
        foreach (char ch in text)
        {
            h ^= ch;
            h = unchecked(h * 16777619); // unsigned arithmetic keeps the low 32 bits
        }
        return h;
    }

    /// <summary>Fold a 32-bit hash to 16 bits by xoring its two halves, so that it fits in a cell of the
    /// table.</summary>
    public static uint Fold16(uint h) => (h >> 16) ^ (h % 65536);

    /// <summary>A 16-bit hash as four hexadecimal digits.</summary>
    public static string Hex4(uint h)
    {
        const string digits = "0123456789abcdef";
        string result = "";
        for (int shift = 12; shift >= 0; shift -= 4)
        {
            result += digits[(int)((h >> shift) % 16)];
        }
        return result;
    }

    /// <summary>A record's hash covers the previous record's hash and its own content.</summary>
    public static uint RecordHash(uint previous, string content) => Fold16(Fnv1a(Hex4(previous) + "|" + content));

    public sealed class AuditLog(Tracer t)
    {
        public TracedGrid Table { get; } = t.Table("log", [], ["previous hash", "record", "hash"]); // grows a row per record
        private readonly List<uint> _previous = []; // what each row stores, column by column
        private readonly List<string> _content = [];
        private readonly List<uint> _hash = [];

        public int Count => _hash.Count;
        public uint Head => _hash[^1];

        /// <summary>Add a record that points back at the current last record. Return the new head
        /// hash.</summary>
        public uint Append(string content)
        {
            uint previous = _hash.Count > 0 ? _hash[^1] : Genesis;
            uint h = RecordHash(previous, content);
            int row = Table.AddRow((_hash.Count + 1).ToString());
            Table.SetText(row, Previous, Hex4(previous));
            Table.SetText(row, Content, content);
            Table.SetText(row, Hash, Hex4(h));
            _previous.Add(previous);
            _content.Add(content);
            _hash.Add(h);
            return h;
        }

        /// <summary>Someone with write access changes the content of one record, and then recomputes the
        /// hashes of `rehash` records from there on, to cover the change.</summary>
        public void Tamper(int row, string content, int rehash)
        {
            _content[row] = content;
            Table.SetText(row, Content, content);
            Table.Mark(row, Content, "pivot");
            for (int r = row; r < Math.Min(row + rehash, _hash.Count); r++)
            {
                if (r > row)
                {
                    _previous[r] = _hash[r - 1];
                    Table.SetText(r, Previous, Hex4(_previous[r]));
                    Table.Mark(r, Previous, "pivot");
                }
                _hash[r] = RecordHash(_previous[r], _content[r]);
                Table.SetText(r, Hash, Hex4(_hash[r]));
                Table.Mark(r, Hash, "pivot");
            }
        }

        /// <summary>Walk the chain from the first record. Return the row of the first record that cannot be
        /// trusted, or the number of records if the chain is whole.</summary>
        public int Verify(Tracer t)
        {
            uint expected = Genesis; // the hash the next record must point back to
            for (int row = 0; row < _hash.Count; row++)
            {
                Table.Mark(row, Previous, "active");
                if (_previous[row] != expected)
                {
                    t.Note($"Record {row + 1} points back at {Hex4(_previous[row])}, but record {row} now "
                        + $"hashes to {Hex4(expected)}: record {row} was changed after record {row + 1} was written");
                    return Distrust(row - 1);
                }
                Table.Mark(row, Hash, "active");
                uint computed = RecordHash(_previous[row], _content[row]);
                if (computed != _hash[row])
                {
                    t.Note($"Record {row + 1} hashes to {Hex4(computed)}, not the {Hex4(_hash[row])} stored "
                        + "with it: its content was changed");
                    return Distrust(row);
                }
                foreach (int column in Columns)
                {
                    Table.Mark(row, column, "done");
                }
                expected = _hash[row];
            }
            return _hash.Count;
        }

        /// <summary>Nothing from the first bad record on can be trusted.</summary>
        private int Distrust(int first)
        {
            for (int row = first; row < _hash.Count; row++)
            {
                foreach (int column in Columns)
                {
                    Table.Mark(row, column, "rejected");
                }
            }
            return first;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Verified");
        t.Legend("rejected", "Not trusted");
        t.Legend("pivot", "Changed");
        var log = new AuditLog(t);
        uint head = Genesis;
        foreach (JsonElement content in input.GetProperty("records").EnumerateArray())
        {
            head = log.Append(content.GetString()!);
        }
        t.Set("head hash, kept elsewhere", Hex4(head));
        int records = log.Count;
        int changed = records; // the row that was changed, if any
        if (input.TryGetProperty("tamper", out JsonElement change))
        {
            changed = change.GetProperty("row").GetInt32();
            log.Tamper(changed, change.GetProperty("content").GetString()!, change.GetProperty("rehash").GetInt32());
        }
        int good = log.Verify(t);
        if (good < records && good > changed)
        {
            t.Note($"The chain breaks at record {good + 1}, but the change was made in record {changed + 1}: "
                + "recomputing the hashes after it moved the break later and did not remove it");
        }
        else if (good == 0)
        {
            t.Note($"The first record was changed, so none of the {records} records can be trusted");
        }
        else if (good < records)
        {
            t.Note($"Records 1 to {good} are intact; records {good + 1} to {records} cannot be trusted");
        }
        else if (log.Head != head)
        {
            t.Set("head hash now", Hex4(log.Head));
            log.Table.Mark(records - 1, Hash, "rejected");
            t.Note($"Every link checks out, but the last hash is {Hex4(log.Head)}, not the {Hex4(head)} kept "
                + "elsewhere: the chain was rewritten from the change to the end");
        }
        else
        {
            t.Note($"All {records} records verify, and the last hash matches the copy kept elsewhere");
        }
    }
}
