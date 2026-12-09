// Cuckoo hashing: two tables and two hash functions. Every key is in one of its two homes,
// so a lookup reads at most two buckets; an insert makes room by pushing a key to its other home.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** A set of non-negative integers in two tables of the same size, one key to a bucket. */
public final class CuckooHashing {
    /** Placements one insert may make before the tables are rebuilt. */
    public static final int MAX_MOVES = 6;

    private final Tracer t;
    private final TracedBuckets[] tables;
    private int count;

    public CuckooHashing(Tracer t, int buckets) {
        this.t = t;
        TracedBuckets first = t.buckets("first table", buckets);
        TracedBuckets second = t.buckets("second table", buckets);
        this.tables = new TracedBuckets[] {first, second};
    }

    /** The number of buckets in each table. */
    public int buckets() {
        return tables[0].count();
    }

    /** The two hash functions: a key's home in the first table (0) and in the second (1). */
    public int home(int which, int key) {
        if (which == 0) {
            return key % buckets();
        }
        return (key / buckets()) % buckets();
    }

    /** Put both hash values of a key in the variables panel. */
    private void showHomes(int key) {
        int n = buckets();
        t.set("h1", key + " mod " + n + " = " + home(0, key));
        t.set("h2", "(" + key + " div " + n + ") mod " + n + " = " + home(1, key));
    }

    /** Which table holds the key, or -1. Reads the key's two homes and nothing else. */
    private int find(int key) {
        showHomes(key);
        for (int which = 0; which < 2; which++) {
            int bucket = home(which, key);
            tables[which].probe(bucket);
            if (tables[which].size(bucket) == 1 && tables[which].key(bucket, 0) == key) {
                return which;
            }
        }
        return -1;
    }

    public boolean contains(int key) {
        return find(key) != -1;
    }

    /** Add a key. Returns false if it was already there. */
    public boolean add(int key) {
        if (find(key) != -1) {
            return false;
        }
        int homeless = place(key);
        if (homeless != -1) {
            rebuild(homeless);
        }
        count++;
        return true;
    }

    /**
     * Put a key in its home in the first table, pushing out whatever is there.
     *
     * <p>The key pushed out goes to its home in the other table, and so on. Returns -1 once a
     * key lands in an empty bucket, or the key left without a bucket after MAX_MOVES placements.
     */
    private int place(int key) {
        int carried = key;
        int which = 0;
        for (int move = 0; move < MAX_MOVES; move++) {
            TracedBuckets table = tables[which];
            int bucket = home(which, carried);
            table.probe(bucket);
            if (table.size(bucket) == 0) {
                table.put(bucket, carried);
                return -1;
            }
            int evicted = table.key(bucket, 0);
            table.remove(bucket, 0);
            table.put(bucket, carried);
            carried = evicted;
            which = 1 - which;
            String name = which == 0 ? "first" : "second";
            t.note(carried + " is pushed out and goes to its home in the " + name + " table");
            showHomes(carried);
        }
        return carried;
    }

    /** Double both tables and place every key again, until every key has a bucket. */
    private void rebuild(int homeless) {
        List<Integer> keys = toList();
        keys.add(homeless);
        while (true) {
            t.note(MAX_MOVES + " placements and " + homeless + " still has no bucket: grow both tables to "
                    + 2 * buckets() + " buckets and place every key again");
            int size = 2 * buckets();
            tables[0].resize(size);
            tables[1].resize(size);
            homeless = -1;
            for (int key : keys) {
                showHomes(key);
                homeless = place(key);
                if (homeless != -1) {
                    break;
                }
            }
            if (homeless == -1) {
                return;
            }
        }
    }

    /** Remove a key. Returns false if it was not there. */
    public boolean remove(int key) {
        int which = find(key);
        if (which == -1) {
            return false;
        }
        tables[which].remove(home(which, key), 0);
        count--;
        return true;
    }

    /** Every key: the first table bucket by bucket, then the second. Untraced. */
    public List<Integer> toList() {
        List<Integer> keys = new ArrayList<>();
        for (TracedBuckets table : tables) {
            for (int bucket = 0; bucket < table.count(); bucket++) {
                if (table.size(bucket) == 1) {
                    keys.add(table.peekKey(bucket, 0));
                }
            }
        }
        return keys;
    }

    /** The number of keys in the set. */
    public int count() {
        return count;
    }

    public static void run(Json input, Tracer t) {
        CuckooHashing keys = new CuckooHashing(t, input.get("buckets").asInt());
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
