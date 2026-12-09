// A cuckoo filter: a few bits per word answer "was this word added?" with "definitely not"
// or "probably yes". It keeps a short fingerprint of each word in one of two buckets, and unlike
// a Bloom filter it can remove a word again.
package topics.hashing;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedBuckets;
import algoviz.Tracer;

/**
 * A multiset of words stored as fingerprints in buckets of {@code slots} entries each.
 *
 * <p>The number of buckets must be a power of two, at least 2, so that {@code i xor offset(f)}
 * always names another bucket and applying it twice leads back to {@code i}.
 */
public final class CuckooFilter {
    /** Fingerprints run from 1 to 15: four bits, with 0 kept for "empty". */
    public static final int FINGERPRINTS = 15;
    /** Fingerprints one insert may push out before the filter counts as full. */
    public static final int MAX_KICKS = 8;

    private final Tracer t;
    private final int slots;
    private final Prng prng;
    private final TracedBuckets table;
    private int stash = 0; // a fingerprint with no bucket after a failed insert; 0 when there is none
    private int stashBucket = 0;

    public CuckooFilter(Tracer t, int buckets, int slots, long seed) {
        this.t = t;
        this.slots = slots;
        this.prng = new Prng(seed);
        this.table = t.buckets("filter", buckets);
    }

    /** A number computed from every letter of the word. Each multiplier gives a different function. */
    static int hashOf(String word, int multiplier) {
        long h = 0;
        for (int k = 0; k < word.length(); k++) {
            h = (h * multiplier + word.charAt(k)) & 0x7FFFFFFF; // keep 31 bits: the same in every language
        }
        return (int) h;
    }

    /** A hash of the fingerprint alone, so that either bucket can be found from the other. */
    static int fingerprintHash(int fingerprint) {
        return (int) (fingerprint * 2654435761L % 4294967296L / 65536);
    }

    public int fingerprint(String word) {
        return hashOf(word, 37) % FINGERPRINTS + 1;
    }

    public int firstBucket(String word) {
        return hashOf(word, 31) % table.count();
    }

    /** What to xor a bucket number with to reach the other bucket: from 1 to buckets - 1, never 0. */
    public int offset(int fingerprint) {
        return 1 + fingerprintHash(fingerprint) % (table.count() - 1);
    }

    /** The fingerprint's other bucket, worked out from this one and the fingerprint alone. */
    public int otherBucket(int bucket, int fingerprint) {
        return bucket ^ offset(fingerprint);
    }

    /** The word's fingerprint and its two buckets, shown in the variables panel: {fingerprint, first, second}. */
    private int[] locate(String word) {
        int fingerprint = fingerprint(word);
        int first = firstBucket(word);
        int second = otherBucket(first, fingerprint);
        t.set("fingerprint", word + ": " + fingerprint);
        t.set("buckets", "i1 = " + first + ", i2 = " + first + " xor " + offset(fingerprint) + " = " + second);
        return new int[] {fingerprint, first, second};
    }

    /** Where the fingerprint is in the bucket, or -1. */
    private int find(int bucket, int fingerprint) {
        table.probe(bucket);
        for (int i = 0; i < table.size(bucket); i++) {
            if (table.key(bucket, i) == fingerprint) {
                return i;
            }
        }
        return -1;
    }

    /** Store the word's fingerprint. Returns false if the filter is already full. */
    public boolean add(String word) {
        if (stash != 0) {
            t.note("The filter is full: a fingerprint is already waiting in the stash");
            return false;
        }
        int[] at = locate(word);
        int fingerprint = at[0];
        for (int home : new int[] {at[1], at[2]}) {
            table.probe(home);
            if (table.size(home) < slots) {
                table.put(home, fingerprint);
                return true;
            }
        }
        // Both buckets are full: push a fingerprint out and send it to its other bucket.
        int bucket = prng.nextInt(2) == 0 ? at[1] : at[2];
        for (int kick = 0; kick < MAX_KICKS; kick++) {
            int victimSlot = prng.nextInt(slots);
            int victim = table.key(bucket, victimSlot);
            table.remove(bucket, victimSlot);
            table.put(bucket, fingerprint);
            fingerprint = victim;
            bucket = otherBucket(bucket, fingerprint);
            t.note("Fingerprint " + fingerprint + " is pushed out and goes to its other bucket, " + bucket);
            table.probe(bucket);
            if (table.size(bucket) < slots) {
                table.put(bucket, fingerprint);
                return true;
            }
        }
        t.note(MAX_KICKS + " fingerprints moved and " + fingerprint + " still has no room: keep it in the stash");
        stash = fingerprint;
        stashBucket = bucket;
        t.set("stash", fingerprint + " (bucket " + bucket + ")");
        return true;
    }

    private boolean inStash(int[] at) {
        return stash == at[0] && (stashBucket == at[1] || stashBucket == at[2]);
    }

    /** False means the word was never added. True means it probably was. */
    public boolean mightContain(String word) {
        int[] at = locate(word);
        if (find(at[1], at[0]) != -1 || find(at[2], at[0]) != -1) {
            t.note(word + ": probably added, because fingerprint " + at[0] + " is in one of its buckets");
            return true;
        }
        if (inStash(at)) {
            t.note(word + ": probably added, because fingerprint " + at[0] + " is in the stash");
            return true;
        }
        t.note(word + ": definitely not added, because neither bucket holds fingerprint " + at[0]);
        return false;
    }

    /** Remove one copy of the word's fingerprint. Only remove words that were added. */
    public boolean remove(String word) {
        int[] at = locate(word);
        for (int bucket : new int[] {at[1], at[2]}) {
            int i = find(bucket, at[0]);
            if (i != -1) {
                table.remove(bucket, i);
                return true;
            }
        }
        if (inStash(at)) {
            stash = 0;
            t.set("stash", null);
            return true;
        }
        return false;
    }

    public static void run(Json input, Tracer t) {
        CuckooFilter words = new CuckooFilter(t, input.get("buckets").asInt(), input.get("slots").asInt(),
                input.get("seed").asLong());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            String word = operation.get(1).asString();
            switch (name) {
                case "add" -> words.add(word);
                case "query" -> words.mightContain(word);
                case "remove" -> words.remove(word);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
