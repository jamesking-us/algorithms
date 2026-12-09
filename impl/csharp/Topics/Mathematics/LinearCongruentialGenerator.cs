// Linear congruential generator: pseudo-random numbers from one multiplication, one addition and one remainder.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class LinearCongruentialGenerator
{
    /// <summary>
    /// The whole generator: each number is computed from the one before it and from nothing else.
    /// The product is taken in 64 bits, where two numbers below 2^31 cannot overflow.
    /// </summary>
    public static int NextState(int state, long multiplier, long increment, int modulus) =>
        (int)((multiplier * state + increment) % modulus);

    /// <summary>
    /// Generate <paramref name="count"/> numbers after the seed, watching for the first one that comes back.
    /// Return (lead, period): how many numbers come before the cycle and how long the cycle is,
    /// or null if no number came back.
    /// The seed must be below the modulus, and the modulus, multiplier and increment below 2^31.
    /// </summary>
    public static (int Lead, int Period)? Generate(int multiplier, int increment, int modulus, int seed, int count, Tracer t)
    {
        int[] numbers = new int[count + 1];
        numbers[0] = seed;
        TracedArray sequence = t.Array("sequence", numbers);
        int[] firstSeen = new int[modulus]; // firstSeen[x]: the position where x first appeared
        Array.Fill(firstSeen, -1);
        firstSeen[seed] = 0;
        int lead = 0, period = 0; // the period stays 0 until a number comes back
        int state = seed;
        for (int i = 1; i <= count; i++)
        {
            state = NextState(state, multiplier, increment, modulus);
            sequence.Set(i, state);
            if (period > 0)
            {
                sequence.Range("repeat", lead + period, i);
            }
            else if (firstSeen[state] < 0)
            {
                firstSeen[state] = i;
                sequence.Range("generated", 0, i);
            }
            else
            {
                // The same number again. The next one depends only on this one, so everything repeats.
                lead = firstSeen[state];
                period = i - lead;
                sequence.Mark(lead, "active");
                sequence.Mark(i, "active");
                sequence.Range("generated", 0, -1);
                if (lead > 0)
                {
                    sequence.Range("lead-in", 0, lead - 1);
                }
                sequence.Range("cycle", lead, i - 1);
                sequence.Range("repeat", i, i);
                t.Set("period", period);
            }
        }
        return period > 0 ? (lead, period) : null;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Generate(input.GetProperty("multiplier").GetInt32(), input.GetProperty("increment").GetInt32(),
            input.GetProperty("modulus").GetInt32(), input.GetProperty("seed").GetInt32(),
            input.GetProperty("count").GetInt32(), t);
}
