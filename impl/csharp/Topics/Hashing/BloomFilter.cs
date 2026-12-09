// A Bloom filter: a few bits per key answer "was this key added?" with "definitely not"
// or "probably yes", without storing the keys.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>A set of words that can be added to and asked about, but never listed or removed from.</summary>
public sealed class BloomFilter(Tracer t, int size)
{
    private static readonly int[] Multipliers = [31, 37, 41]; // one hash function for each multiplier

    private readonly TracedArray _bits = t.Array("bits", new int[size]);

    /// <summary>A number computed from every letter of the word. Each multiplier gives a different function.</summary>
    public static int HashOf(string word, int multiplier)
    {
        long h = 0;
        foreach (char letter in word)
        {
            // Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
            h = (h * multiplier + letter) & 0x7fffffff;
        }
        return (int)h;
    }

    /// <summary>The three bits that belong to a word: one from each hash function.</summary>
    public int[] Positions(string word)
    {
        int[] positions = new int[Multipliers.Length];
        for (int k = 0; k < Multipliers.Length; k++)
        {
            positions[k] = HashOf(word, Multipliers[k]) % _bits.Length;
        }
        return positions;
    }

    /// <summary>Hash the word three ways and point at its three bits.</summary>
    private int[] Locate(string word)
    {
        int[] positions = Positions(word);
        t.Set("hash", $"{word}: bits {positions[0]}, {positions[1]}, {positions[2]}");
        for (int k = 0; k < positions.Length; k++)
        {
            _bits.Pointer($"h{k + 1}", positions[k]);
        }
        return positions;
    }

    /// <summary>Set the word's three bits.</summary>
    public void Add(string word)
    {
        foreach (int position in Locate(word))
        {
            _bits.Set(position, 1);
        }
    }

    /// <summary>False means the word was never added. True means it probably was.</summary>
    public bool MightContain(string word)
    {
        foreach (int position in Locate(word))
        {
            if (_bits.Get(position) == 0)
            {
                t.Note($"{word}: definitely not added, because bit {position} is 0");
                return false;
            }
        }
        t.Note($"{word}: probably added, because all three bits are 1");
        return true;
    }

    /// <summary>The bits, untraced.</summary>
    public int[] ToArray() => _bits.ToArray();

    public static void Run(JsonElement input, Tracer t)
    {
        var words = new BloomFilter(t, input.GetProperty("bits").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            string word = operation[1].GetString()!;
            switch (name)
            {
                case "add":
                    words.Add(word);
                    break;
                case "query":
                    words.MightContain(word);
                    break;
            }
        }
    }
}
