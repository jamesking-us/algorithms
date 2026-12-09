// Bogosort: shuffle the values at random until they happen to come out in order.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class Bogosort
{
    /// <summary>Shuffle a until it is sorted, giving up after maxShuffles shuffles. Returns whether it is sorted.</summary>
    public static bool Sort(TracedArray a, Prng prng, Tracer t, int maxShuffles)
    {
        int shuffles = 0;
        while (!IsSorted(a))
        {
            if (shuffles == maxShuffles)
            {
                t.Note($"Still not sorted after {maxShuffles} shuffles: giving up");
                return false;
            }
            Shuffle(a, prng);
            shuffles++;
            t.Set("shuffles", shuffles);
        }
        for (int i = 0; i < a.Length; i++)
        {
            a.Mark(i, "done");
        }
        return true;
    }

    /// <summary>Is every value at most the one after it? Stops at the first pair out of order.</summary>
    private static bool IsSorted(TracedArray a)
    {
        for (int i = 0; i < a.Length - 1; i++)
        {
            if (a.Less(i + 1, i))
            {
                return false;
            }
        }
        return true;
    }

    /// <summary>Fisher-Yates, so every order is equally likely: position i swaps with a random position up to i.</summary>
    private static void Shuffle(TracedArray a, Prng prng)
    {
        for (int i = a.Length - 1; i > 0; i--)
        {
            int j = prng.NextInt(i + 1);
            if (j != i)
            {
                a.Swap(i, j);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t) =>
        Sort(t.Array("a", input.GetProperty("values")), new Prng(input.GetProperty("seed").GetUInt64()), t,
            input.GetProperty("max_shuffles").GetInt32());
}
