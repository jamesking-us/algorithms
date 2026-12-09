namespace Algoviz;

/// <summary>SplitMix64, as specified in spec/trace-v1.md.</summary>
public sealed class Prng(ulong seed)
{
    private ulong _state = seed;

    public ulong NextU64()
    {
        unchecked
        {
            _state += 0x9E3779B97F4A7C15UL;
            ulong z = _state;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9UL;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBUL;
            return z ^ (z >> 31);
        }
    }

    /// <summary>Uniform-enough integer in [0, bound).</summary>
    public int NextInt(int bound) => (int)(NextU64() % (ulong)bound);

    /// <summary>Double in [0, 1).</summary>
    public double NextDouble() => (NextU64() >> 11) * (1.0 / 9007199254740992.0);

    /// <summary>Approximately standard normal: the sum of twelve uniform numbers, minus six.</summary>
    public double NextGaussian()
    {
        double total = 0.0;
        for (int k = 0; k < 12; k++)
        {
            total += NextDouble();
        }
        return total - 6.0;
    }

    public void Shuffle<T>(IList<T> items)
    {
        for (int i = items.Count - 1; i > 0; i--)
        {
            int j = NextInt(i + 1);
            (items[i], items[j]) = (items[j], items[i]);
        }
    }
}
