// Fisher-Yates shuffle: put the values in a uniformly random order with one pass of swaps.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class FisherYatesShuffle
{
    /// <summary>Shuffle the array in place so that every ordering is equally likely.</summary>
    public static void Shuffle(TracedArray a, Prng prng)
    {
        for (int i = a.Length - 1; i > 0; i--)
        {
            a.Range("unshuffled part", 0, i);
            int j = prng.NextInt(i + 1); // any position of the unshuffled part, i itself included
            a.Pointer("j", j);
            a.Swap(i, j);
            a.Mark(i, "done");
        }
        a.Range("unshuffled part", 0, -1);
        a.Pointer("j", -1);
        if (a.Length > 0)
        {
            a.Mark(0, "done"); // the one value left has nowhere else to go
        }
    }

    public static void Run(JsonElement input, Tracer t) =>
        Shuffle(t.Array("a", input.GetProperty("values")), new Prng(input.GetProperty("seed").GetUInt64()));
}
