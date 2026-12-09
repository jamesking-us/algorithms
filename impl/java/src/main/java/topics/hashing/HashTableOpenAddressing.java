// A hash table with open addressing: every key lives in the bucket array itself, and a
// collision is resolved by trying the next bucket (linear probing).
package topics.hashing;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** A set of non-negative integers. */
public final class HashTableOpenAddressing {
    private static final double MAX_LOAD = 0.5; // grow when more than half the buckets hold a key or a tombstone

    private final Tracer t;
    private final TracedBuckets table;
    private boolean[] tombstone; // buckets a key was removed from
    private int count; // keys
    private int used; // keys and tombstones

    /** The bucket holding the key (or -1), and the bucket a new key should go in. */
    private record Search(int found, int free) {}

    public HashTableOpenAddressing(Tracer t, int buckets) {
        this.t = t;
        this.table = t.buckets("table", buckets);
        this.tombstone = new boolean[buckets];
    }

    /** The hash function: the bucket a key is tried in first, its home. */
    public int bucketOf(int key) {
        return key % table.count();
    }

    /**
     * Probe bucket after bucket from the key's home. A new key goes in the first tombstone
     * passed, otherwise in the empty bucket that ended the search.
     */
    private Search search(int key) {
        int bucket = bucketOf(key);
        t.set("hash", key + " mod " + table.count() + " = " + bucket);
        int free = -1;
        while (true) {
            table.probe(bucket);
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
            bucket = (bucket + 1) % table.count();
        }
    }

    public boolean contains(int key) {
        Search result = search(key);
        return result.found() != -1;
    }

    /** Add a key. Returns false if it was already there. */
    public boolean add(int key) {
        Search result = search(key);
        if (result.found() != -1) {
            return false;
        }
        if (tombstone[result.free()]) {
            tombstone[result.free()] = false;
            table.mark(result.free(), "idle"); // reuse the tombstone
        } else {
            used++;
        }
        table.put(result.free(), key);
        count++;
        if (used > MAX_LOAD * table.count()) {
            grow();
        }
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

    /** Double the number of buckets and put every key back. Tombstones are not kept. */
    private void grow() {
        List<Integer> keys = toList();
        t.note("More than half used: double the buckets and rehash every key");
        table.resize(2 * table.count());
        tombstone = new boolean[table.count()];
        used = keys.size();
        for (int key : keys) {
            int bucket = bucketOf(key);
            while (table.size(bucket) == 1) {
                bucket = (bucket + 1) % table.count();
            }
            table.put(bucket, key);
        }
    }

    /** Every key, bucket by bucket, untraced. */
    public List<Integer> toList() {
        List<Integer> keys = new ArrayList<>();
        for (int bucket = 0; bucket < table.count(); bucket++) {
            if (table.size(bucket) == 1) {
                keys.add(table.peekKey(bucket, 0));
            }
        }
        return keys;
    }

    /** The number of keys. */
    public int count() {
        return count;
    }

    /** The number of buckets holding a key or a tombstone. */
    public int used() {
        return used;
    }

    public boolean isTombstone(int bucket) {
        return tombstone[bucket];
    }

    public static void run(Json input, Tracer t) {
        HashTableOpenAddressing keys = new HashTableOpenAddressing(t, input.get("buckets").asInt());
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
