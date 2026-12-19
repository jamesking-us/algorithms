// A CPU cache: memory is read in blocks of a few words, and the cache keeps a few blocks close to the
// processor. An address splits into a tag, a set index and an offset: the block may only go into the lines of
// its set, and when they are all taken the line least recently used is replaced. The same addresses run
// through a direct-mapped cache (one line per set), set-associative caches and a fully associative one, and
// every miss is classified: compulsory (the block was never read before), capacity (even the fully
// associative cache had evicted it) or conflict (only the set it maps to was too small).
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class CacheSimulator
{
    public const int Hits = 0, Compulsory = 1, Capacity = 2, Conflict = 3; // columns of the misses table
    private static readonly string[] States = ["done", "frontier", "target", "rejected"]; // how each outcome is marked
    private const int TagColumn = 0, WordsColumn = 1, UsedColumn = 2; // columns of the cache table

    /// <summary>`lines` lines of `block` words, grouped into sets of `ways` lines. A block may only go into the
    /// set numbered (block number mod sets); within the set a miss replaces the line least recently used.</summary>
    public sealed class Cache(int lines, int ways, int block)
    {
        private readonly int _sets = lines / ways;
        private readonly int[] _tag = Enumerable.Repeat(-1, lines).ToArray(); // line w of set s is s * ways + w
        private readonly int[] _used = Enumerable.Repeat(-1, lines).ToArray(); // when each line was last used

        /// <summary>The address as (tag, set index, offset within the block).</summary>
        public (int Tag, int Index, int Offset) Split(int address) =>
            (address / block / _sets, address / block % _sets, address % block);

        /// <summary>Read the word at `address` at time `now`. Returns whether it hit, the line that holds its
        /// block now, and the tag that line held before (-1 if it was empty or the access hit).</summary>
        public (bool Hit, int Line, int Evicted) Access(int address, int now)
        {
            (int tag, int index, _) = Split(address);
            int first = index * ways;
            int victim = first;
            for (int line = first; line < first + ways; line++)
            {
                if (_tag[line] == tag)
                {
                    _used[line] = now;
                    return (true, line, -1);
                }
                if (_used[line] < _used[victim])
                {
                    victim = line; // an empty line has never been used, so it goes first
                }
            }
            int evicted = _tag[victim];
            _tag[victim] = tag;
            _used[victim] = now;
            return (false, victim, evicted);
        }
    }

    private static List<string> LineNames(int lines, int ways)
    {
        int sets = lines / ways;
        List<string> names = [];
        for (int s = 0; s < sets; s++)
        {
            for (int w = 0; w < ways; w++)
            {
                names.Add(ways == 1 ? $"set {s}" : sets == 1 ? $"way {w}" : $"set {s} way {w}");
            }
        }
        return names;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Hit");
        t.Legend("frontier", "Compulsory miss");
        t.Legend("target", "Capacity miss");
        t.Legend("rejected", "Conflict miss");
        int block = input.GetProperty("block").GetInt32();
        int lines = input.GetProperty("lines").GetInt32();
        int shownWays = input.GetProperty("ways").GetInt32();
        int[] addresses = input.GetProperty("addresses").EnumerateArray().Select(a => a.GetInt32()).ToArray();
        List<int> associativity = [1];
        while (associativity[^1] < lines)
        {
            associativity.Add(associativity[^1] * 2);
        }
        string[] names = associativity.Select(ways => ways == 1 ? "direct-mapped" : $"{ways}-way").ToArray();
        Cache[] caches = associativity.Select(ways => new Cache(lines, ways, block)).ToArray();
        int shown = associativity.IndexOf(shownWays); // the cache drawn line by line
        List<int> blocks = addresses.Select(address => address / block).Distinct().Order().ToList(); // the blocks the program touches
        TracedGrid memory = t.Table("memory", blocks.Select(b => $"block {b}").ToList(),
            Enumerable.Range(0, block).Select(k => $"+{k}").ToList());
        for (int row = 0; row < blocks.Count; row++)
        {
            for (int k = 0; k < block; k++)
            {
                memory.Set(row, k, blocks[row] * block + k);
            }
        }
        TracedGrid table = t.Table("cache", LineNames(lines, shownWays), ["tag", "words", "last use"]);
        TracedGrid counts = t.Table("misses", names, ["hits", "compulsory", "capacity", "conflict"]);
        int[,] tally = new int[caches.Length, 4];
        for (int row = 0; row < caches.Length; row++)
        {
            for (int column = 0; column < 4; column++)
            {
                counts.Set(row, column, 0);
            }
        }
        HashSet<int> seen = []; // blocks read at least once
        bool[] explained = new bool[4];
        for (int now = 0; now < addresses.Length; now++)
        {
            int address = addresses[now];
            (int tag, int index, int offset) = caches[shown].Split(address);
            t.Set("address", $"{address} = tag {tag}, set {index}, offset {offset}");
            int number = address / block;
            bool firstTime = seen.Add(number);
            var results = caches.Select(cache => cache.Access(address, now)).ToArray();
            bool held = results[^1].Hit; // did the fully associative cache, the last, still hold the block?
            int[] kinds = new int[caches.Length];
            for (int row = 0; row < caches.Length; row++)
            {
                int outcome = results[row].Hit ? Hits : firstTime ? Compulsory : !held ? Capacity : Conflict;
                kinds[row] = outcome;
                tally[row, outcome]++;
                counts.Set(row, outcome, tally[row, outcome]);
            }
            (bool hit, int line, int evicted) = results[shown];
            int kind = kinds[shown];
            if (!hit)
            {
                table.Set(line, TagColumn, tag);
                table.SetText(line, WordsColumn, $"{number * block}-{number * block + block - 1}");
            }
            table.Set(line, UsedColumn, now);
            table.Mark(line, TagColumn, States[kind]);
            memory.Mark(blocks.IndexOf(number), offset, States[kind]);
            if (kind != Hits && !explained[kind])
            {
                explained[kind] = true;
                if (kind == Compulsory)
                {
                    t.Note($"Block {number} has never been read: a compulsory miss brings in all {block} words, " +
                           $"{number * block} to {number * block + block - 1}");
                }
                else if (kind == Capacity)
                {
                    t.Note($"Block {number} was read before and evicted: even a fully associative cache of {lines} " +
                           "lines would have lost it. A capacity miss");
                }
                else
                {
                    t.Note($"Block {number} was pushed out of set {index} by other blocks that map to it, though a fully " +
                           $"associative cache of the same size still holds it: a conflict miss. It replaces tag {evicted}");
                }
            }
        }
        string summary = string.Join(", ", Enumerable.Range(0, caches.Length).Select(row => $"{names[row]} {tally[row, Hits]}"));
        t.Note($"Hits out of {addresses.Length}: {summary}");
    }
}
