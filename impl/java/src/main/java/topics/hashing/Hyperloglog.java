// HyperLogLog: estimate how many different items a stream holds from a few small registers,
// each remembering the longest run of leading zeros seen among the hashes sent to it.
package topics.hashing;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.HashSet;
import java.util.Set;

/** A counter of distinct items with 2^indexBits registers, for indexBits from 4 to 8. */
public final class Hyperloglog {
    /** Every item is hashed to this many bits. */
    public static final int HASH_BITS = 16;

    private final Tracer t;
    private final int indexBits;
    private final int restBits;
    private final TracedArray registers;

    public Hyperloglog(Tracer t, int indexBits) {
        this.t = t;
        this.indexBits = indexBits;
        this.restBits = HASH_BITS - indexBits;
        this.registers = t.array("registers", new int[1 << indexBits]);
    }

    /** A 16-bit hash of a non-negative integer, scrambled so that every bit looks like a coin toss. */
    public static int hashOf(int item) {
        int h = item + 0x9E3779B9; // int arithmetic wraps round, keeping 32 bits
        h ^= h >>> 16;
        h *= 0x85EBCA6B;
        h ^= h >>> 13;
        h *= 0xC2B2AE35;
        h ^= h >>> 16;
        return h >>> 16; // the top 16 of the 32 bits
    }

    /** A number written in binary with exactly {@code width} digits. */
    private static String bits(int value, int width) {
        StringBuilder text = new StringBuilder();
        for (int k = width - 1; k >= 0; k--) {
            text.append(((value >> k) & 1) == 1 ? "1" : "0");
        }
        return text.toString();
    }

    /** The constant that corrects the bias of the harmonic mean for m registers. */
    private static double alpha(int m) {
        if (m == 16) {
            return 0.673;
        }
        if (m == 32) {
            return 0.697;
        }
        if (m == 64) {
            return 0.709;
        }
        return 0.7213 / (1.0 + 1.079 / m);
    }

    /** Which register an item is sent to: the first indexBits bits of its hash. */
    public int registerOf(int item) {
        return hashOf(item) >> restBits;
    }

    /**
     * Where the first 1 is among the remaining bits of the hash, counting from 1.
     *
     * <p>A hash whose remaining bits are all 0 gets one more than their number.
     */
    public int rankOf(int item) {
        int rest = hashOf(item) & ((1 << restBits) - 1);
        int rank = 1;
        int probe = 1 << (restBits - 1);
        while (probe > 0 && (rest & probe) == 0) {
            rank += 1;
            probe >>= 1;
        }
        return rank;
    }

    /** Whether adding the item would change a register. Untraced. */
    public boolean raises(int item) {
        return rankOf(item) > registers.peek(registerOf(item));
    }

    /** Take one item of the stream into account. */
    public void add(int item) {
        int h = hashOf(item);
        int register = registerOf(item);
        int rank = rankOf(item);
        int rest = h & ((1 << restBits) - 1);
        t.set("hash", item + ": " + bits(register, indexBits) + " | " + bits(rest, restBits));
        registers.pointer("register", register);
        t.set("rank", rank);
        if (rank > registers.get(register)) {
            registers.set(register, rank); // a register keeps the largest rank it has seen
        }
    }

    /** About how many different items have been added. */
    public int estimate() {
        int m = registers.size();
        double total = 0.0; // the sum of 2^-register over all registers
        int zeros = 0;
        for (int j = 0; j < m; j++) {
            int value = registers.peek(j);
            total += 1.0 / (1 << value);
            if (value == 0) {
                zeros += 1;
            }
        }
        int raw = (int) (alpha(m) * m * m / total);
        t.set("zero registers", zeros);
        t.set("raw estimate", raw);
        int estimate = raw;
        if (raw <= 5 * m / 2 && zeros > 0) {
            // Few items and registers still untouched: counting the untouched ones is more accurate.
            estimate = (int) (m * Fmath.log((double) m / zeros));
            t.note("The raw estimate " + raw + " is small and " + zeros + " of the " + m
                    + " registers are still zero: use " + m + " × ln(" + m + "/" + zeros + ") instead");
        }
        t.set("estimate", estimate);
        return estimate;
    }

    public static void run(Json input, Tracer t) {
        Hyperloglog counter = new Hyperloglog(t, input.get("index_bits").asInt());
        int shown = input.get("shown").asInt(); // this many items are shown in full; after that, only those that raise a register
        Set<Integer> seen = new HashSet<>(); // the exact answer, which costs the memory the registers save
        int added = 0;
        for (Json stream : input.get("streams").asList()) {
            for (Json entry : stream.asList()) {
                int item = entry.asInt();
                if (added == shown) {
                    t.note("From here on, only the items that raise a register are shown");
                }
                boolean quiet = added >= shown && !counter.raises(item);
                if (quiet) {
                    t.pause();
                }
                counter.add(item);
                if (quiet) {
                    t.resume();
                }
                seen.add(item);
                added += 1;
            }
            int estimate = counter.estimate();
            t.note("After " + added + " items the estimate is " + estimate
                    + " distinct items. The true count is " + seen.size());
        }
    }
}
