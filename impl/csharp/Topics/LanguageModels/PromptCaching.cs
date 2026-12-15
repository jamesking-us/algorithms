// Prompt caching: every request of an agent session re-sends the whole prompt, block after block.
// The cache remembers the prefixes of earlier requests by their hash. The longest prefix found there
// is billed at the cheap read rate, the rest at the write rate, and the new prefix is stored for the
// next request. An entry that is not read again within the time to live expires.
//
// No language model runs here: the requests are scripted, and a block's text is a short label that
// stands for its content. The prices are illustrative.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class PromptCaching
{
    private const uint FnvOffset = 2166136261;
    private const uint FnvPrime = 16777619;

    private const int Key = 0, Tokens = 1, Expires = 2, Reads = 3; // the columns of the cache table
    private const int Read = 0, Written = 1, Cost = 2, Uncached = 3; // the rows of the bill

    public sealed record Block(string Name, string Text, int Tokens);

    public sealed record Request(int At, List<Block> Blocks);

    public sealed record Prices(int Input, int CacheWrite, int CacheRead);

    /// <summary>Carry the 32-bit FNV-1a hash h on over the characters of text.</summary>
    public static uint Fnv1a(uint h, string text)
    {
        foreach (char ch in text)
        {
            h ^= ch;
            h = unchecked(h * FnvPrime);
        }
        return h;
    }

    /// <summary>keys[k] is the hash of blocks 0..k together: change one block and every later key changes.</summary>
    private static List<uint> PrefixKeys(List<Block> blocks)
    {
        var keys = new List<uint>();
        uint h = FnvOffset;
        foreach (Block block in blocks)
        {
            h = Fnv1a(h, block.Name + ":" + block.Text + "\n");
            keys.Add(h);
        }
        return keys;
    }

    /// <summary>The last four hexadecimal digits of a key, to show in a cell.</summary>
    private static string Short(uint key)
    {
        const string digits = "0123456789abcdef";
        string text = "";
        for (int shift = 12; shift >= 0; shift -= 4)
        {
            text += digits[(int)((key >> shift) & 15)];
        }
        return text;
    }

    /// <summary>Stored prefixes by key. Each lives ttl minutes after it was last written or read.</summary>
    private sealed class PromptCache(int ttl, Tracer t)
    {
        private readonly TracedGrid _entries = t.Table("cache", new List<string>(), ["key", "tokens", "expires", "reads"]);
        private readonly Dictionary<uint, int> _rowOf = []; // key -> row of the live entry
        private readonly List<uint> _keys = []; // by row
        private readonly List<int> _expires = []; // by row
        private readonly List<int> _reads = []; // by row

        /// <summary>Drop every entry whose time has run out.</summary>
        public void Expire(int now)
        {
            for (int row = 0; row < _keys.Count; row++)
            {
                if (_rowOf.TryGetValue(_keys[row], out int live) && live == row && _expires[row] <= now)
                {
                    _rowOf.Remove(_keys[row]);
                    _entries.Mark(row, Expires, "rejected");
                }
            }
        }

        /// <summary>Is this prefix stored? Reading it keeps it alive for another ttl.</summary>
        public bool Read(uint key, int now)
        {
            if (!_rowOf.TryGetValue(key, out int row))
            {
                return false;
            }
            _expires[row] = now + ttl;
            _reads[row]++;
            _entries.Set(row, Expires, _expires[row]);
            _entries.Set(row, Reads, _reads[row]);
            return true;
        }

        /// <summary>Store a new prefix.</summary>
        public void Write(uint key, int tokens, int now, string label)
        {
            int row = _entries.AddRow(label);
            _rowOf[key] = row;
            _keys.Add(key);
            _expires.Add(now + ttl);
            _reads.Add(0);
            _entries.SetText(row, Key, Short(key));
            _entries.Set(row, Tokens, tokens);
            _entries.Set(row, Expires, now + ttl);
            _entries.Set(row, Reads, 0);
        }
    }

    /// <summary>Bill every request with the cache. Return the total cost with it and without it.</summary>
    public static (int Total, int Uncached) Serve(List<Request> requests, Prices prices, int ttl, Tracer t)
    {
        List<Block> longest = requests[0].Blocks;
        foreach (Request request in requests)
        {
            if (request.Blocks.Count > longest.Count)
            {
                longest = request.Blocks;
            }
        }
        List<string> positions = longest.Select((block, k) => $"{k + 1} {block.Name}").ToList();
        List<string> numbers = Enumerable.Range(1, requests.Count).Select(c => c.ToString()).ToList();
        TracedGrid prompt = t.Table("prompt", positions, numbers);
        TracedGrid bill = t.Table("bill", ["tokens read", "tokens written", "cost", "cost uncached"], numbers);
        var cache = new PromptCache(ttl, t);
        TracedPlot chart = t.Plot("total cost", ["with cache", "without cache"], "request", "cost");
        int total = 0;
        int totalUncached = 0;
        int tokensRead = 0;
        int tokensSent = 0;
        for (int c = 0; c < requests.Count; c++)
        {
            int now = requests[c].At;
            List<Block> blocks = requests[c].Blocks;
            t.Set("minute", now);
            cache.Expire(now);
            for (int k = 0; k < blocks.Count; k++)
            {
                prompt.Set(k, c, blocks[k].Tokens);
            }
            List<uint> keys = PrefixKeys(blocks);

            // The longest stored prefix: try the whole request first, then one block fewer each time.
            int hit = blocks.Count;
            while (hit > 0)
            {
                prompt.Get(hit - 1, c);
                if (cache.Read(keys[hit - 1], now))
                {
                    break;
                }
                hit--;
            }
            int read = 0;
            int written = 0;
            for (int k = 0; k < blocks.Count; k++)
            {
                if (k < hit)
                {
                    read += blocks[k].Tokens;
                    prompt.Mark(k, c, "done");
                }
                else
                {
                    written += blocks[k].Tokens;
                    prompt.Mark(k, c, "frontier");
                }
            }
            if (hit < blocks.Count)
            {
                cache.Write(keys[^1], read + written, now, $"request {c + 1}");
            }
            if (hit == 0 && c > 0)
            {
                t.Note($"Request {c + 1}: no stored prefix matches, not even the first block alone. "
                    + $"All {written} tokens are written again");
            }

            int cost = read * prices.CacheRead + written * prices.CacheWrite;
            int uncached = (read + written) * prices.Input;
            bill.Set(Read, c, read);
            bill.Set(Written, c, written);
            bill.Set(Cost, c, cost);
            bill.Set(Uncached, c, uncached);
            total += cost;
            totalUncached += uncached;
            tokensRead += read;
            tokensSent += read + written;
            chart.Add("with cache", c + 1, total);
            chart.Add("without cache", c + 1, totalUncached);
            t.Set("cache hit rate", $"{100 * tokensRead / tokensSent}%");
        }
        t.Set("total cost", total);
        t.Set("total cost uncached", totalUncached);
        return (total, totalUncached);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Cache read");
        t.Legend("frontier", "Cache write");
        t.Legend("rejected", "Expired");
        var requests = new List<Request>();
        foreach (JsonElement item in input.GetProperty("requests").EnumerateArray())
        {
            List<Block> blocks = item.GetProperty("blocks").EnumerateArray()
                .Select(b => new Block(b[0].GetString()!, b[1].GetString()!, b[2].GetInt32())).ToList();
            requests.Add(new Request(item.GetProperty("at").GetInt32(), blocks));
        }
        JsonElement p = input.GetProperty("prices");
        var prices = new Prices(p.GetProperty("input").GetInt32(), p.GetProperty("cache_write").GetInt32(),
            p.GetProperty("cache_read").GetInt32());
        Serve(requests, prices, input.GetProperty("ttl").GetInt32(), t);
    }
}
