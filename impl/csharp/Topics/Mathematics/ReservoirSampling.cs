// Reservoir sampling: keep a fair random sample of k items from a stream whose length is not known in advance.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class ReservoirSampling
{
    /// <summary>Return k items of the stream, read once from front to back, every item equally likely to be among them.</summary>
    public static int[] ReservoirSample(TracedArray stream, int k, Prng prng, Tracer t)
    {
        TracedArray reservoir = t.Array("reservoir", new int[k]);
        int[] keptFrom = new int[k]; // where in the stream each kept item came from, to colour the picture
        Array.Fill(keptFrom, -1);
        for (int i = 0; i < stream.Length; i++)
        {
            stream.Pointer("item", i);
            int item = stream.Get(i);
            int slot;
            if (i < k)
            {
                slot = i; // the first k items fill the reservoir
            }
            else
            {
                slot = prng.NextInt(i + 1); // one of i + 1 positions: k of them are in the reservoir
                t.Set("random position", slot);
            }
            if (slot < k)
            {
                if (keptFrom[slot] >= 0)
                {
                    stream.Mark(keptFrom[slot], "rejected"); // the item that was there leaves the sample
                }
                reservoir.Set(slot, item);
                keptFrom[slot] = i;
                stream.Mark(i, "path");
            }
            else
            {
                stream.Mark(i, "rejected");
            }
        }
        stream.Pointer("item", -1);
        return reservoir.ToArray()[..Math.Min(k, stream.Length)];
    }

    public static void Run(JsonElement input, Tracer t) =>
        ReservoirSample(t.Array("stream", input.GetProperty("stream")), input.GetProperty("k").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()), t);
}
