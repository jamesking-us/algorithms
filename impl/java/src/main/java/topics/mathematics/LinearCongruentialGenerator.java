// Linear congruential generator: pseudo-random numbers from one multiplication, one addition and one remainder.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.Arrays;
import java.util.Optional;

public final class LinearCongruentialGenerator {
    private LinearCongruentialGenerator() {}

    /** Where the sequence starts to repeat: how many numbers come before the cycle, and how long the cycle is. */
    public record Cycle(int lead, int period) {}

    /**
     * The whole generator: each number is computed from the one before it and from nothing else.
     * The product is taken in 64 bits, where two numbers below 2^31 cannot overflow.
     */
    public static int nextState(int state, long multiplier, long increment, int modulus) {
        return (int) ((multiplier * state + increment) % modulus);
    }

    /**
     * Generate {@code count} numbers after the seed, watching for the first one that comes back.
     * Return the cycle, or nothing if no number came back.
     * The seed must be below the modulus, and the modulus, multiplier and increment below 2^31.
     */
    public static Optional<Cycle> generate(int multiplier, int increment, int modulus, int seed, int count, Tracer t) {
        int[] numbers = new int[count + 1];
        numbers[0] = seed;
        TracedArray sequence = t.array("sequence", numbers);
        int[] firstSeen = new int[modulus]; // firstSeen[x]: the position where x first appeared
        Arrays.fill(firstSeen, -1);
        firstSeen[seed] = 0;
        int lead = 0, period = 0; // the period stays 0 until a number comes back
        int state = seed;
        for (int i = 1; i <= count; i++) {
            state = nextState(state, multiplier, increment, modulus);
            sequence.set(i, state);
            if (period > 0) {
                sequence.range("repeat", lead + period, i);
            } else if (firstSeen[state] < 0) {
                firstSeen[state] = i;
                sequence.range("generated", 0, i);
            } else {
                // The same number again. The next one depends only on this one, so everything repeats.
                lead = firstSeen[state];
                period = i - lead;
                sequence.mark(lead, "active");
                sequence.mark(i, "active");
                sequence.range("generated", 0, -1);
                if (lead > 0) {
                    sequence.range("lead-in", 0, lead - 1);
                }
                sequence.range("cycle", lead, i - 1);
                sequence.range("repeat", i, i);
                t.set("period", period);
            }
        }
        return period > 0 ? Optional.of(new Cycle(lead, period)) : Optional.empty();
    }

    public static void run(Json input, Tracer t) {
        generate(input.get("multiplier").asInt(), input.get("increment").asInt(), input.get("modulus").asInt(),
                input.get("seed").asInt(), input.get("count").asInt(), t);
    }
}
