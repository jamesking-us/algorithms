// Heavy hitters: find the items that make up a large share of a stream with k counters, whatever
// the number of different items. Misra-Gries decrements every counter when a new item finds none
// free; Space-Saving instead hands the smallest counter to the newcomer. Misra-Gries keeps every item seen
// more than n / (k + 1) times, and Space-Saving every item seen more than n / k times. A Count-Min sketch
// of the same size is computed for comparison.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

public static class HeavyHitters
{
    private const int Item = 0, Count = 1, Over = 2; // the columns of the counter tables
    private const long Prime = 2147483647; // 2^31 - 1, for the Count-Min comparison: the hashing of hashing/count-min-sketch
    private static readonly long[] A = [742938285, 950706376];
    private static readonly long[] B = [11, 23];

    private static List<string> SlotNames(int k) => Enumerable.Range(1, k).Select(slot => slot.ToString()).ToList();

    /// <summary>k counters, each holding an item and a count that is never more than the item's true count.</summary>
    public sealed class MisraGries
    {
        private readonly Tracer _t;
        private readonly TracedGrid _table;
        private readonly string[] _items; // "" is a free counter
        private readonly int[] _counts;
        public int Rounds; // how often every counter was decremented: the most any count is too low

        public MisraGries(int k, Tracer t)
        {
            _t = t;
            _table = t.Table("Misra-Gries", SlotNames(k), ["item", "count"]);
            _items = Enumerable.Repeat("", k).ToArray();
            _counts = new int[k];
        }

        public void Add(string item)
        {
            for (int slot = 0; slot < _items.Length; slot++)
            {
                if (_items[slot] == item)
                {
                    _counts[slot]++;
                    _table.Set(slot, Count, _counts[slot]);
                    return;
                }
            }
            for (int slot = 0; slot < _items.Length; slot++)
            {
                if (_items[slot] == "")
                {
                    _items[slot] = item;
                    _counts[slot] = 1;
                    _table.SetText(slot, Item, item);
                    _table.Set(slot, Count, 1);
                    return;
                }
            }
            // No counter for it and none free: the item and one occurrence of every counted item cancel out.
            Rounds++;
            _t.Set("decrement rounds", Rounds);
            for (int slot = 0; slot < _items.Length; slot++)
            {
                _counts[slot]--;
                if (_counts[slot] == 0)
                {
                    _items[slot] = "";
                    _table.Clear(slot, Item);
                    _table.Clear(slot, Count);
                }
                else
                {
                    _table.Set(slot, Count, _counts[slot]);
                }
            }
        }

        public int Estimate(string item)
        {
            for (int slot = 0; slot < _items.Length; slot++)
            {
                if (_items[slot] == item) return _counts[slot];
            }
            return 0;
        }
    }

    /// <summary>k counters that are never too low: a newcomer takes over the smallest counter and its count.</summary>
    public sealed class SpaceSaving
    {
        private readonly TracedGrid _table;
        private readonly string[] _items;
        private readonly int[] _counts;
        private readonly int[] _over; // how much of the count may belong to the items that held the counter before

        public SpaceSaving(int k, Tracer t)
        {
            _table = t.Table("Space-Saving", SlotNames(k), ["item", "count", "over"]);
            _items = Enumerable.Repeat("", k).ToArray();
            _counts = new int[k];
            _over = new int[k];
        }

        public void Add(string item)
        {
            for (int slot = 0; slot < _items.Length; slot++)
            {
                if (_items[slot] == item)
                {
                    _counts[slot]++;
                    _table.Set(slot, Count, _counts[slot]);
                    return;
                }
            }
            for (int slot = 0; slot < _items.Length; slot++)
            {
                if (_items[slot] == "")
                {
                    _items[slot] = item;
                    _counts[slot] = 1;
                    _table.SetText(slot, Item, item);
                    _table.Set(slot, Count, 1);
                    _table.Set(slot, Over, 0);
                    return;
                }
            }
            int smallest = 0;
            for (int slot = 1; slot < _items.Length; slot++)
            {
                if (_counts[slot] < _counts[smallest]) smallest = slot;
            }
            // The newcomer may have been seen before, up to that many times, while it held no counter.
            _items[smallest] = item;
            _over[smallest] = _counts[smallest];
            _counts[smallest]++;
            _table.SetText(smallest, Item, item);
            _table.Set(smallest, Count, _counts[smallest]);
            _table.Set(smallest, Over, _over[smallest]);
        }

        /// <summary>The item's count, or -1 if it holds no counter (it was seen at most the smallest count times).</summary>
        public int Estimate(string item)
        {
            for (int slot = 0; slot < _items.Length; slot++)
            {
                if (_items[slot] == item) return _counts[slot];
            }
            return -1;
        }
    }

    private static long CodeOf(string word)
    {
        long h = 0;
        foreach (char letter in word) h = (h * 31 + letter) & 0x7FFFFFFF;
        return h;
    }

    /// <summary>A Count-Min sketch of two rows of `width` counters, as much memory as the k items and counts.</summary>
    public static int CountMin(IReadOnlyList<string> stream, int width, string item)
    {
        int best = stream.Count;
        for (int row = 0; row < 2; row++)
        {
            long column = ((A[row] * CodeOf(item) + B[row]) % Prime) % width;
            int counter = 0;
            foreach (string seen in stream)
            {
                if (((A[row] * CodeOf(seen) + B[row]) % Prime) % width == column) counter++;
            }
            best = Math.Min(best, counter);
        }
        return best;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int k = input.GetProperty("counters").GetInt32();
        var items = input.GetProperty("stream").EnumerateArray().Select(item => item.GetString()!).ToList();
        t.Legend("target", "Heavy");
        TracedSymbolQueue stream = t.SymbolQueue("stream");
        foreach (string item in items) stream.Push(item);
        var misraGries = new MisraGries(k, t);
        var spaceSaving = new SpaceSaving(k, t);
        int n = items.Count;
        t.Set("threshold", $"more than {n}/{k + 1}");
        while (!stream.IsEmpty)
        {
            string item = stream.Pop();
            misraGries.Add(item);
            spaceSaving.Add(item);
        }

        // Compare with the exact counts, which take a counter for every different item.
        var distinct = new List<string>();
        foreach (string item in items)
        {
            if (!distinct.Contains(item)) distinct.Add(item);
        }
        TracedGrid compare = t.Table("counts", distinct, ["exact", "Misra-Gries", "Space-Saving", "Count-Min"]);
        var heavy = new List<string>();
        for (int row = 0; row < distinct.Count; row++)
        {
            string item = distinct[row];
            int exact = items.Count(seen => seen == item);
            compare.Set(row, 0, exact);
            compare.Set(row, 1, misraGries.Estimate(item));
            int saved = spaceSaving.Estimate(item);
            if (saved >= 0)
            {
                compare.Set(row, 2, saved);
            }
            else
            {
                compare.SetText(row, 2, "-");
            }
            compare.Set(row, 3, CountMin(items, k, item));
            if (exact * (k + 1) > n)
            {
                compare.Mark(row, 0, "target");
                heavy.Add($"{item} ({exact})");
            }
        }
        if (heavy.Count > 0)
        {
            t.Note($"Seen more than {n}/{k + 1} times, so certain to hold a Misra-Gries counter: {string.Join(", ", heavy)}");
        }
        else
        {
            t.Note($"No item is seen more than {n}/{k + 1} times: the counters promise nothing");
        }
        t.Note($"Misra-Gries counts are at most {misraGries.Rounds} too low; Space-Saving counts at most 'over' too high");
    }
}
