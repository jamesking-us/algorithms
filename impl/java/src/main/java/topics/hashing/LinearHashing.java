// Linear hashing: a hash table that grows one bucket at a time. Each overflow splits the
// bucket at the split pointer, which sweeps the table in order, whichever bucket overflowed.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;

/**
 * A set of non-negative integers in buckets of {@code capacity} keys, plus overflow chains.
 *
 * <p>The table starts with {@code initial} buckets and may grow to {@code room}. In round
 * {@code level} the hash is key mod (initial * 2^level); buckets before the split pointer have
 * already been split this round, and their keys are placed by the next round's hash instead.
 */
public final class LinearHashing {
    private final Tracer t;
    private final int initial;
    private final int capacity;
    private int level = 0;
    private int split = 0; // the next bucket to split
    private final TracedBuckets table;

    public LinearHashing(Tracer t, int initial, int capacity, int room) {
        this.t = t;
        this.initial = initial;
        this.capacity = capacity;
        this.table = t.buckets("table", room);
        t.legend("pivot", "Next to split");
        table.mark(0, "pivot");
        show();
    }

    /** The number of buckets in use. */
    public int buckets() {
        return (initial << level) + split;
    }

    private void show() {
        t.set("level", level);
        t.set("split pointer", split);
        t.set("buckets in use", buckets());
    }

    /** The key's bucket: by this round's hash, or the next round's if that bucket is already split. */
    public int address(int key) {
        int size = initial << level;
        int bucket = key % size;
        if (bucket < split) {
            bucket = key % (2 * size);
            t.set("hash", key + " mod " + size + " = " + key % size + ", already split: " + key + " mod " + 2 * size
                    + " = " + bucket);
        } else {
            t.set("hash", key + " mod " + size + " = " + bucket);
        }
        return bucket;
    }

    private boolean find(int bucket, int key) {
        table.probe(bucket);
        for (int i = 0; i < table.size(bucket); i++) {
            if (table.key(bucket, i) == key) {
                return true;
            }
        }
        return false;
    }

    public boolean contains(int key) {
        return find(address(key), key);
    }

    /** Add a key. Returns false if it was already there. An overflow triggers one split. */
    public boolean add(int key) {
        int bucket = address(key);
        if (find(bucket, key)) {
            return false;
        }
        boolean overflow = table.size(bucket) >= capacity;
        table.put(bucket, key);
        if (overflow) {
            t.note("Bucket " + bucket + " holds more than " + capacity + " keys: " + key + " goes on its overflow chain");
            splitNext();
        }
        return true;
    }

    /** Split the bucket at the split pointer into itself and one new bucket at the end. */
    private void splitNext() {
        int size = initial << level;
        if (size + split == table.count()) {
            t.note("There is no room for another bucket, so the table does not grow");
            return;
        }
        int old = split;
        int fresh = old + size;
        t.note("Split bucket " + old + ", the one at the split pointer: its keys are rehashed mod " + 2 * size + ", into "
                + old + " or " + fresh);
        table.probe(old);
        int i = 0;
        while (i < table.size(old)) {
            int key = table.key(old, i);
            if (key % (2 * size) == fresh) {
                table.remove(old, i);
                table.put(fresh, key);
            } else {
                i++;
            }
        }
        table.mark(old, "idle");
        split++;
        if (split == size) {
            level++;
            split = 0;
            t.note("Every bucket of the round is split: the table has " + 2 * size + " buckets and the pointer goes back to 0");
        }
        table.mark(split, "pivot");
        show();
    }

    public static void run(Json input, Tracer t) {
        LinearHashing table = new LinearHashing(t, input.get("buckets").asInt(), input.get("capacity").asInt(),
                input.get("room").asInt());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int key = operation.get(1).asInt();
            switch (name) {
                case "add" -> table.add(key);
                case "contains" -> table.contains(key);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
