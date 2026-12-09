// Hopscotch hashing: open addressing in which every key lies within H buckets of its home.
// An insert finds a free bucket further on and hops it back, key by key, into that range.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;

/**
 * A set of non-negative integers, one key to a bucket, each within {@code reach} buckets of its home.
 *
 * <p>Each bucket also shows its key's distance from home, which is always less than {@code reach}.
 */
public final class HopscotchHashing {
    private final Tracer t;
    private final int reach; // H, the size of a neighbourhood
    private final TracedBuckets table;
    private int count;

    public HopscotchHashing(Tracer t, int buckets, int reach) {
        this.t = t;
        this.reach = reach;
        this.table = t.buckets("table", buckets);
    }

    /** The hash function: the first bucket of the key's neighbourhood. */
    public int home(int key) {
        return key % table.count();
    }

    private int showHome(int key) {
        int n = table.count();
        int home = home(key);
        int last = (home + reach - 1) % n;
        t.set("hash", key + " mod " + n + " = " + home + ": neighbourhood " + home + " to " + last);
        return home;
    }

    /** The bucket holding the key, or -1. Looks in the key's neighbourhood and nowhere else. */
    public int find(int key) {
        int home = showHome(key);
        for (int distance = 0; distance < reach; distance++) {
            int bucket = (home + distance) % table.count();
            table.probe(bucket);
            if (table.size(bucket) == 1 && table.key(bucket, 0) == key) {
                return bucket;
            }
        }
        return -1;
    }

    public boolean contains(int key) {
        return find(key) != -1;
    }

    /** Add a key. Returns false if it was already there or no free bucket can be brought near. */
    public boolean add(int key) {
        if (find(key) != -1) {
            return false;
        }
        int n = table.count();
        if (count == n) {
            t.note("The table is full");
            return false;
        }
        int home = home(key);
        // Linear probing for the nearest free bucket, which may lie outside the neighbourhood.
        int distance = 0;
        int free = home;
        table.probe(free);
        while (table.size(free) == 1) {
            distance++;
            free = (home + distance) % n;
            table.probe(free);
        }
        while (distance >= reach) {
            t.note("Bucket " + free + " is free but " + distance + " from home: bring it nearer");
            int hop = hopBack(free);
            if (hop == 0) {
                t.note("No key before bucket " + free + " may move into it: the table would have to grow");
                return false;
            }
            free = (free - hop + n) % n;
            distance -= hop;
        }
        table.put(free, key, distance);
        count++;
        return true;
    }

    /**
     * Move a key from one of the H - 1 buckets before {@code free} into it, the furthest that may go.
     *
     * <p>A key may move only if it stays within reach of its own home. Returns how far back the
     * free bucket went, or 0 if no key could move.
     */
    private int hopBack(int free) {
        int n = table.count();
        for (int back = reach - 1; back > 0; back--) {
            int bucket = (free - back + n) % n;
            table.probe(bucket);
            int resident = table.key(bucket, 0);
            int moved = table.value(bucket, 0) + back; // its distance from home after the move
            if (moved < reach) {
                t.note("Key " + resident + " moves from bucket " + bucket + " to " + free + ", " + moved + " from its home");
                table.remove(bucket, 0);
                table.put(free, resident, moved);
                return back;
            }
        }
        return 0;
    }

    /** Remove a key. Nothing else moves, and no tombstone is needed. */
    public boolean remove(int key) {
        int bucket = find(key);
        if (bucket == -1) {
            return false;
        }
        table.remove(bucket, 0);
        count--;
        return true;
    }

    public static void run(Json input, Tracer t) {
        HopscotchHashing keys = new HopscotchHashing(t, input.get("buckets").asInt(), input.get("reach").asInt());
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
