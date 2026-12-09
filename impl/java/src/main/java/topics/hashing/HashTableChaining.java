// A hash table with separate chaining: each bucket holds a list of the keys that hash to it.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** A set of non-negative integers. */
public final class HashTableChaining {
    private static final double MAX_LOAD = 1.0; // grow when there are more keys than buckets

    private final Tracer t;
    private final TracedBuckets table;
    private int count;

    public HashTableChaining(Tracer t, int buckets) {
        this.t = t;
        this.table = t.buckets("table", buckets);
    }

    /** The hash function: which bucket a key belongs in. */
    public int bucketOf(int key) {
        return key % table.count();
    }

    /** Where the key is in the bucket's chain, or -1. Compares one entry at a time. */
    private int position(int bucket, int key) {
        for (int i = 0; i < table.size(bucket); i++) {
            if (table.key(bucket, i) == key) {
                return i;
            }
        }
        return -1;
    }

    /** Hash the key and go to its bucket. */
    private int findBucket(int key) {
        int bucket = bucketOf(key);
        t.set("hash", key + " mod " + table.count() + " = " + bucket);
        table.probe(bucket);
        return bucket;
    }

    public boolean contains(int key) {
        int bucket = findBucket(key);
        return position(bucket, key) != -1;
    }

    /** Add a key. Returns false if it was already there. */
    public boolean add(int key) {
        int bucket = findBucket(key);
        if (position(bucket, key) != -1) {
            return false;
        }
        table.put(bucket, key);
        count++;
        if (count > MAX_LOAD * table.count()) {
            grow();
        }
        return true;
    }

    /** Remove a key. Returns false if it was not there. */
    public boolean remove(int key) {
        int bucket = findBucket(key);
        int i = position(bucket, key);
        if (i == -1) {
            return false;
        }
        table.remove(bucket, i);
        count--;
        return true;
    }

    /** Double the number of buckets and put every key in its new bucket. */
    private void grow() {
        List<Integer> keys = toList();
        t.note("Too full: double the buckets and rehash every key");
        table.resize(2 * table.count());
        for (int key : keys) {
            table.put(bucketOf(key), key);
        }
    }

    /** Every key, bucket by bucket, untraced. */
    public List<Integer> toList() {
        List<Integer> keys = new ArrayList<>();
        for (int bucket = 0; bucket < table.count(); bucket++) {
            for (int i = 0; i < table.size(bucket); i++) {
                keys.add(table.peekKey(bucket, i));
            }
        }
        return keys;
    }

    public static void run(Json input, Tracer t) {
        HashTableChaining keys = new HashTableChaining(t, input.get("buckets").asInt());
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
