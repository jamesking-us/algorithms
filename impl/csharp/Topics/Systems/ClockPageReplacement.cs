// Clock page replacement: the frames form a circle with a hand. Each frame has a reference bit
// that a use sets; to find a victim the hand sweeps round, clearing set bits, and evicts the first
// page whose bit is already clear.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class ClockPageReplacement
{
    /// <summary>The faults LRU takes on the same references, for comparison. Untraced.</summary>
    public static int LruFaults(IReadOnlyList<int> references, int frameCount)
    {
        var recent = new List<int>(); // least recently used first
        int faults = 0;
        foreach (int page in references)
        {
            if (!recent.Remove(page))
            {
                faults++;
                if (recent.Count == frameCount)
                {
                    recent.RemoveAt(0);
                }
            }
            recent.Add(page);
        }
        return faults;
    }

    /// <summary>Serve every reference with the clock policy. Pages are numbered 0 to 9, so the
    /// references can be shown as a string of digits. Return the number of faults.</summary>
    public static int Clock(IReadOnlyList<int> references, int frameCount, Tracer t)
    {
        TracedText trace = t.Text("references", string.Concat(references));
        TracedArray frames = t.Array("frames", new int[frameCount]);
        TracedArray bits = t.Array("reference bits", new int[frameCount]);
        frames.Extent(0, frameCount); // every frame starts empty
        bits.Extent(0, frameCount);
        int hand = 0;
        int loaded = 0;
        int faults = 0;
        frames.Pointer("hand", hand);
        bits.Pointer("hand", hand);
        for (int now = 0; now < references.Count; now++)
        {
            trace.Pointer("now", now);
            int page = trace.Get(now) - '0';
            int frame = -1;
            for (int f = 0; f < loaded; f++)
            {
                if (frames.Peek(f) == page)
                {
                    frame = f;
                    break;
                }
            }
            if (frame >= 0)
            {
                bits.Set(frame, 1); // a hit only sets the bit: no list to reorder, unlike LRU
                trace.Mark(now, "target");
                continue;
            }

            faults++;
            t.Set("faults", faults);
            trace.Mark(now, "frontier");
            if (loaded < frameCount)
            {
                loaded++; // an empty frame is still free: the hand is on it
            }
            else
            {
                while (bits.Get(hand) == 1)
                {
                    bits.Set(hand, 0); // a second chance: clear the bit and move on
                    hand = (hand + 1) % frameCount;
                    frames.Pointer("hand", hand);
                    bits.Pointer("hand", hand);
                }
                t.Note($"Evict page {frames.Peek(hand)}: its reference bit is clear");
            }
            frames.Set(hand, page);
            bits.Set(hand, 1);
            hand = (hand + 1) % frameCount;
            frames.Pointer("hand", hand);
            bits.Pointer("hand", hand);
        }
        trace.Pointer("now", -1);
        return faults;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var references = input.GetProperty("references").EnumerateArray().Select(page => page.GetInt32()).ToList();
        int frameCount = input.GetProperty("frames").GetInt32();
        t.Set("LRU faults", LruFaults(references, frameCount));
        Clock(references, frameCount, t);
    }
}
