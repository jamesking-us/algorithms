// HyperLogLog: estimate how many different items a stream holds from a few small registers,
// each remembering the longest run of leading zeros seen among the hashes sent to it.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>A counter of distinct items with 2^indexBits registers, for indexBits from 4 to 8.</summary>
public sealed class Hyperloglog(Tracer t, int indexBits)
{
    /// <summary>Every item is hashed to this many bits.</summary>
    public const int HashBits = 16;

    private readonly int _restBits = HashBits - indexBits;
    private readonly TracedArray _registers = t.Array("registers", new int[1 << indexBits]);

    /// <summary>A 16-bit hash of a non-negative integer, scrambled so that every bit looks like a coin toss.</summary>
    public static int HashOf(int item)
    {
        uint h = (uint)item + 0x9E3779B9; // unsigned arithmetic keeps 32 bits
        h ^= h >> 16;
        h *= 0x85EBCA6B;
        h ^= h >> 13;
        h *= 0xC2B2AE35;
        h ^= h >> 16;
        return (int)(h >> 16); // the top 16 of the 32 bits
    }

    /// <summary>A number written in binary with exactly <c>width</c> digits.</summary>
    private static string Bits(int value, int width)
    {
        string text = "";
        for (int k = width - 1; k >= 0; k--)
        {
            text += ((value >> k) & 1) == 1 ? "1" : "0";
        }
        return text;
    }

    /// <summary>The constant that corrects the bias of the harmonic mean for m registers.</summary>
    private static double Alpha(int m)
    {
        if (m == 16)
        {
            return 0.673;
        }
        if (m == 32)
        {
            return 0.697;
        }
        if (m == 64)
        {
            return 0.709;
        }
        return 0.7213 / (1.0 + 1.079 / m);
    }

    /// <summary>Which register an item is sent to: the first indexBits bits of its hash.</summary>
    public int RegisterOf(int item) => HashOf(item) >> _restBits;

    /// <summary>
    /// Where the first 1 is among the remaining bits of the hash, counting from 1.
    /// A hash whose remaining bits are all 0 gets one more than their number.
    /// </summary>
    public int RankOf(int item)
    {
        int rest = HashOf(item) & ((1 << _restBits) - 1);
        int rank = 1;
        int probe = 1 << (_restBits - 1);
        while (probe > 0 && (rest & probe) == 0)
        {
            rank += 1;
            probe >>= 1;
        }
        return rank;
    }

    /// <summary>Whether adding the item would change a register. Untraced.</summary>
    public bool Raises(int item) => RankOf(item) > _registers.Peek(RegisterOf(item));

    /// <summary>Take one item of the stream into account.</summary>
    public void Add(int item)
    {
        int h = HashOf(item);
        int register = RegisterOf(item);
        int rank = RankOf(item);
        int rest = h & ((1 << _restBits) - 1);
        t.Set("hash", $"{item}: {Bits(register, indexBits)} | {Bits(rest, _restBits)}");
        _registers.Pointer("register", register);
        t.Set("rank", rank);
        if (rank > _registers.Get(register))
        {
            _registers.Set(register, rank); // a register keeps the largest rank it has seen
        }
    }

    /// <summary>About how many different items have been added.</summary>
    public int Estimate()
    {
        int m = _registers.Length;
        double total = 0.0; // the sum of 2^-register over all registers
        int zeros = 0;
        for (int j = 0; j < m; j++)
        {
            int value = _registers.Peek(j);
            total += 1.0 / (1 << value);
            if (value == 0)
            {
                zeros += 1;
            }
        }
        int raw = (int)(Alpha(m) * m * m / total);
        t.Set("zero registers", zeros);
        t.Set("raw estimate", raw);
        int estimate = raw;
        if (raw <= 5 * m / 2 && zeros > 0)
        {
            // Few items and registers still untouched: counting the untouched ones is more accurate.
            estimate = (int)(m * Fmath.Log((double)m / zeros));
            t.Note($"The raw estimate {raw} is small and {zeros} of the {m} registers are still zero: use {m} × ln({m}/{zeros}) instead");
        }
        t.Set("estimate", estimate);
        return estimate;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var counter = new Hyperloglog(t, input.GetProperty("index_bits").GetInt32());
        int shown = input.GetProperty("shown").GetInt32(); // this many items are shown in full; after that, only those that raise a register
        var seen = new HashSet<int>(); // the exact answer, which costs the memory the registers save
        int added = 0;
        foreach (JsonElement stream in input.GetProperty("streams").EnumerateArray())
        {
            foreach (JsonElement entry in stream.EnumerateArray())
            {
                int item = entry.GetInt32();
                if (added == shown)
                {
                    t.Note("From here on, only the items that raise a register are shown");
                }
                bool quiet = added >= shown && !counter.Raises(item);
                if (quiet)
                {
                    t.Pause();
                }
                counter.Add(item);
                if (quiet)
                {
                    t.Resume();
                }
                seen.Add(item);
                added += 1;
            }
            int estimate = counter.Estimate();
            t.Note($"After {added} items the estimate is {estimate} distinct items. The true count is {seen.Count}");
        }
    }
}
