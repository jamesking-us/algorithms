// Perfect hashing (FKS): a static set of n keys in O(n) space with lookups that read two
// places. A first hash splits the keys into n buckets; a bucket of b keys gets its own table of
// b^2 slots and its own hash, drawn at random until no two of its keys collide.
package topics.hashing;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedBuckets;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** A set of distinct keys below 101, fixed when it is built. */
public final class PerfectHashing {
    /** Keys must be smaller than this. */
    public static final int PRIME = 101;
    private static final List<String> COLUMNS = List.of("keys", "slots", "a", "b", "tries");

    private final Tracer t;
    private final Prng prng;
    private final TracedBuckets first;
    private final int a;
    private final int b;
    private final TracedGrid params;
    private final List<Integer> starts = new ArrayList<>(); // where each bucket's table begins in the second level
    private final List<Integer> sizes = new ArrayList<>();
    private final TracedBuckets second;

    public PerfectHashing(Tracer t, List<Integer> keys, long seed) {
        this.t = t;
        this.prng = new Prng(seed);
        int n = keys.size();
        this.first = t.buckets("first level", n);
        int[] hash = firstLevel(keys);
        this.a = hash[0];
        this.b = hash[1];
        List<String> rows = new ArrayList<>();
        for (int j = 0; j < n; j++) {
            rows.add(String.valueOf(j));
        }
        this.params = t.table("second-level hashes", rows, COLUMNS);
        List<String> labels = new ArrayList<>();
        for (int j = 0; j < n; j++) {
            int size = first.size(j) * first.size(j);
            starts.add(labels.size());
            sizes.add(size);
            for (int s = 0; s < size; s++) {
                labels.add(j + "." + s);
            }
        }
        this.second = t.buckets("second level", labels.size(), labels);
        for (int j = 0; j < n; j++) {
            secondLevel(j);
        }
    }

    /** A member of the universal family: ((a * key + b) mod 101) mod size. */
    static int universal(int a, int b, int key, int size) {
        return (a * key + b) % PRIME % size;
    }

    /** A random member of the universal family: 1 <= a < 101, 0 <= b < 101. */
    private int[] draw() {
        int a = 1 + prng.nextInt(PRIME - 1);
        int b = prng.nextInt(PRIME);
        return new int[] {a, b};
    }

    /** Hash every key into one of n chains, again until the squares of their lengths sum to at most 4n. */
    private int[] firstLevel(List<Integer> keys) {
        int n = keys.size();
        while (true) {
            int[] hash = draw();
            t.set("h", "((" + hash[0] + "*x + " + hash[1] + ") mod " + PRIME + ") mod " + n);
            for (int key : keys) {
                first.put(universal(hash[0], hash[1], key, n), key);
            }
            int space = 0;
            for (int j = 0; j < n; j++) {
                space += first.size(j) * first.size(j);
            }
            t.set("second-level slots", "sum of squares = " + space + ", at most " + 4 * n);
            if (space <= 4 * n) {
                return hash;
            }
            t.note("The buckets are too uneven: " + space + " slots would be more than " + 4 * n + ". Draw another first hash");
            first.resize(n);
        }
    }

    /** Give bucket j a table of b^2 slots and draw hashes until its keys land in different slots. */
    private void secondLevel(int j) {
        int count = first.size(j);
        int size = sizes.get(j);
        int start = starts.get(j);
        params.set(j, 0, count);
        params.set(j, 1, size);
        if (count == 0) {
            return;
        }
        int tries = 0;
        while (true) {
            tries++;
            int[] hash = draw();
            params.set(j, 2, hash[0]);
            params.set(j, 3, hash[1]);
            params.set(j, 4, tries);
            t.set("h", "((" + hash[0] + "*x + " + hash[1] + ") mod " + PRIME + ") mod " + size);
            List<Integer> placed = new ArrayList<>();
            for (int i = 0; i < count; i++) {
                int key = first.key(j, i);
                int slot = start + universal(hash[0], hash[1], key, size);
                second.probe(slot);
                if (second.size(slot) == 1) {
                    t.note(key + " collides with " + second.peekKey(slot, 0) + " in slot " + j + "." + (slot - start)
                            + ": empty this table and draw again");
                    for (int taken : placed) {
                        second.remove(taken, 0);
                    }
                    break;
                }
                second.put(slot, key);
                placed.add(slot);
            }
            if (placed.size() == count) {
                return;
            }
        }
    }

    /** Two reads: the key's row of parameters, then one slot of the second level. */
    public boolean contains(int key) {
        int n = first.count();
        int j = universal(a, b, key, n);
        t.set("h", "((" + a + "*" + key + " + " + b + ") mod " + PRIME + ") mod " + n + " = " + j);
        int size = sizes.get(j);
        if (size == 0) {
            params.get(j, 1);
            t.note("Bucket " + j + " has no keys, so " + key + " is not in the set");
            return false;
        }
        int ja = params.get(j, 2);
        int jb = params.get(j, 3);
        int slot = universal(ja, jb, key, size);
        t.set("h", "((" + ja + "*" + key + " + " + jb + ") mod " + PRIME + ") mod " + size + " = " + slot);
        int at = starts.get(j) + slot;
        second.probe(at);
        if (second.size(at) == 1 && second.key(at, 0) == key) {
            return true;
        }
        t.note(key + " is not in the set: slot " + j + "." + slot + " is the only place it could be");
        return false;
    }

    public static void run(Json input, Tracer t) {
        List<Integer> keys = new ArrayList<>();
        for (Json key : input.get("keys").asList()) {
            keys.add(key.asInt());
        }
        PerfectHashing set = new PerfectHashing(t, keys, input.get("seed").asLong());
        for (Json key : input.get("lookups").asList()) {
            set.contains(key.asInt());
        }
    }
}
