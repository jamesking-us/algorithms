// Double hashing: open addressing in which a second hash function chooses each key's step,
// so keys that collide in their first bucket go on to different buckets.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;

/**
 * A set of non-negative integers in a table whose number of buckets is prime.
 *
 * <p>Key k is tried in buckets h1, h1 + h2, h1 + 2*h2, ... (mod m), with h1 = k mod m and
 * h2 = 1 + k mod (m - 1). The step h2 is never 0 and, m being prime, shares no factor with
 * m, so the sequence visits every bucket before it repeats.
 */
public final class DoubleHashing {
    private final Tracer t;
    private final TracedBuckets table;
    private final boolean[] tombstone; // buckets a key was removed from
    private int count; // keys

    /** The bucket holding the key (or -1), and the bucket a new key should go in (or -1). */
    private record Search(int found, int free) {}

    public DoubleHashing(Tracer t, int buckets) {
        this.t = t;
        this.table = t.buckets("table", buckets);
        this.tombstone = new boolean[buckets];
    }

    /** The first hash: the bucket a key is tried in first. */
    public int home(int key) {
        return key % table.count();
    }

    /** The second hash: how far apart the buckets a key tries are. From 1 to m - 1. */
    public int step(int key) {
        return 1 + key % (table.count() - 1);
    }

    /**
     * Probe the key's sequence of buckets. A new key goes in the first tombstone passed,
     * otherwise in the empty bucket that ended the search; if there is neither, nowhere.
     */
    private Search search(int key) {
        int m = table.count();
        int home = home(key);
        int step = step(key);
        t.set("h1", key + " mod " + m + " = " + home);
        t.set("h2", "1 + " + key + " mod " + (m - 1) + " = " + step);
        int bucket = home;
        int free = -1;
        StringBuilder sequence = new StringBuilder();
        for (int i = 0; i < m; i++) {
            table.probe(bucket);
            sequence.append(i > 0 ? ", " : "").append(bucket);
            t.set("probe", "(" + home + " + " + i + " × " + step + ") mod " + m + " = " + bucket);
            t.set("sequence", sequence.toString());
            if (table.size(bucket) == 1) {
                if (table.key(bucket, 0) == key) {
                    return new Search(bucket, free);
                }
            } else if (tombstone[bucket]) {
                t.note("A tombstone: a key was removed here, so the search goes on");
                if (free == -1) {
                    free = bucket;
                }
            } else {
                return new Search(-1, free != -1 ? free : bucket); // an empty bucket ends the search
            }
            bucket = (bucket + step) % m;
        }
        t.note("All " + m + " buckets probed: there is no empty bucket to stop at");
        return new Search(-1, free);
    }

    public boolean contains(int key) {
        Search result = search(key);
        return result.found() != -1;
    }

    /** Add a key. Returns false if it was already there or the table is full. */
    public boolean add(int key) {
        Search result = search(key);
        if (result.found() != -1) {
            return false;
        }
        if (result.free() == -1) {
            t.note("No bucket is free: " + key + " cannot be added");
            return false;
        }
        if (tombstone[result.free()]) {
            tombstone[result.free()] = false;
            table.mark(result.free(), "idle"); // reuse the tombstone
        }
        table.put(result.free(), key);
        count++;
        return true;
    }

    /** Remove a key, leaving a tombstone. Returns false if it was not there. */
    public boolean remove(int key) {
        Search result = search(key);
        if (result.found() == -1) {
            return false;
        }
        table.remove(result.found(), 0);
        table.mark(result.found(), "rejected");
        tombstone[result.found()] = true;
        count--;
        return true;
    }

    /** The number of keys. */
    public int count() {
        return count;
    }

    public static void run(Json input, Tracer t) {
        DoubleHashing keys = new DoubleHashing(t, input.get("buckets").asInt());
        t.legend("rejected", "Tombstone");
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int key = operation.get(1).asInt();
            switch (name) {
                case "add" -> keys.add(key);
                case "contains" -> keys.contains(key);
                case "remove" -> keys.remove(key);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
