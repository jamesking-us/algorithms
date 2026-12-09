// A Bloom filter: a few bits per key answer "was this key added?" with "definitely not"
// or "probably yes", without storing the keys.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

/** A set of words that can be added to and asked about, but never listed or removed from. */
public final class BloomFilter {
    private static final int[] MULTIPLIERS = {31, 37, 41}; // one hash function for each multiplier

    private final Tracer t;
    private final TracedArray bits;

    public BloomFilter(Tracer t, int size) {
        this.t = t;
        this.bits = t.array("bits", new int[size]);
    }

    /** A number computed from every letter of the word. Each multiplier gives a different function. */
    public static int hashOf(String word, int multiplier) {
        long h = 0;
        for (int k = 0; k < word.length(); k++) {
            // Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
            h = (h * multiplier + word.charAt(k)) & 0x7fffffff;
        }
        return (int) h;
    }

    /** The three bits that belong to a word: one from each hash function. */
    public int[] positions(String word) {
        int[] positions = new int[MULTIPLIERS.length];
        for (int k = 0; k < MULTIPLIERS.length; k++) {
            positions[k] = hashOf(word, MULTIPLIERS[k]) % bits.size();
        }
        return positions;
    }

    /** Hash the word three ways and point at its three bits. */
    private int[] locate(String word) {
        int[] positions = positions(word);
        t.set("hash", word + ": bits " + positions[0] + ", " + positions[1] + ", " + positions[2]);
        for (int k = 0; k < positions.length; k++) {
            bits.pointer("h" + (k + 1), positions[k]);
        }
        return positions;
    }

    /** Set the word's three bits. */
    public void add(String word) {
        for (int position : locate(word)) {
            bits.set(position, 1);
        }
    }

    /** False means the word was never added. True means it probably was. */
    public boolean mightContain(String word) {
        for (int position : locate(word)) {
            if (bits.get(position) == 0) {
                t.note(word + ": definitely not added, because bit " + position + " is 0");
                return false;
            }
        }
        t.note(word + ": probably added, because all three bits are 1");
        return true;
    }

    /** The bits, untraced. */
    public int[] toArray() {
        return bits.toArray();
    }

    public static void run(Json input, Tracer t) {
        BloomFilter words = new BloomFilter(t, input.get("bits").asInt());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            String word = operation.get(1).asString();
            switch (name) {
                case "add" -> words.add(word);
                case "query" -> words.mightContain(word);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
