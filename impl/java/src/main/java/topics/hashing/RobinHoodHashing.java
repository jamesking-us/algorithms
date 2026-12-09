// Robin Hood hashing: open addressing where a key far from its home takes the bucket of a
// key that is closer to its own, so that no key ends up much further away than the rest.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A set of non-negative integers in a fixed number of buckets.
 *
 * <p>Each bucket holds at most one key, and with it the key's distance from its home
 * bucket: how many buckets past the one its hash names it had to go.
 */
public final class RobinHoodHashing {
    private final Tracer t;
    private final TracedBuckets table;
    private int count;

    public RobinHoodHashing(Tracer t, int buckets) {
        this.t = t;
        this.table = t.buckets("table", buckets);
    }

    /** The hash function: the bucket a key is tried in first. */
    public int home(int key) {
        return key % table.count();
    }

    /** The bucket holding the key, or -1. Stops as soon as the key could not be further on. */
    private int find(int key) {
        int bucket = home(key);
        t.set("hash", key + " mod " + table.count() + " = " + bucket);
        int distance = 0;
        while (distance < table.count()) {
            table.probe(bucket);
            if (table.size(bucket) == 0) {
                return -1;
            }
            if (table.key(bucket, 0) == key) {
                return bucket;
            }
            if (table.value(bucket, 0) < distance) {
                t.note(table.peekKey(bucket, 0) + " is nearer its home than " + key + " would be here, so " + key
                        + " cannot be further on");
                return -1;
            }
            bucket = (bucket + 1) % table.count();
            distance++;
        }
        return -1;
    }

    public boolean contains(int key) {
        return find(key) != -1;
    }

    /** Add a key. Returns false if it was already there or the table is full. */
    public boolean add(int key) {
        if (count == table.count()) {
            t.note("The table is full");
            return false;
        }
        int bucket = home(key);
        t.set("hash", key + " mod " + table.count() + " = " + bucket);
        int carried = key;
        int distance = 0;
        while (true) {
            table.probe(bucket);
            if (table.size(bucket) == 0) {
                table.put(bucket, carried, distance);
                count++;
                return true;
            }
            int resident = table.key(bucket, 0);
            if (resident == carried) {
                return false;
            }
            int residentDistance = table.value(bucket, 0);
            if (residentDistance < distance) {
                // Take from the rich and give to the poor: the key further from home gets the bucket.
                t.note(resident + " is " + residentDistance + " from home and " + carried + " is " + distance + ": "
                        + carried + " takes the bucket and " + resident + " moves on");
                table.remove(bucket, 0);
                table.put(bucket, carried, distance);
                carried = resident;
                distance = residentDistance;
            }
            bucket = (bucket + 1) % table.count();
            distance++;
        }
    }

    /** Remove a key and close the gap by moving the keys after it one bucket back. */
    public boolean remove(int key) {
        int bucket = find(key);
        if (bucket == -1) {
            return false;
        }
        table.remove(bucket, 0);
        count--;
        int following = (bucket + 1) % table.count();
        while (table.size(following) == 1 && table.value(following, 0) > 0) {
            int moved = table.peekKey(following, 0);
            int distance = table.value(following, 0);
            table.remove(following, 0);
            table.put(bucket, moved, distance - 1);
            bucket = following;
            following = (bucket + 1) % table.count();
        }
        return true;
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

    public static void run(Json input, Tracer t) {
        RobinHoodHashing keys = new RobinHoodHashing(t, input.get("buckets").asInt());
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
