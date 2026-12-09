// What a hash set is for: asking "have I seen this value before?" without searching a list.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedBuckets;
import algoviz.TracedList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** A set of non-negative integers: a hash table with separate chaining. */
public final class HashSet {
    private final Tracer t;
    private final TracedBuckets table;
    private int count;

    public HashSet(Tracer t, int buckets) {
        this.t = t;
        this.table = t.buckets("set", buckets);
    }

    /** Hash the key and go to its bucket. */
    private int findBucket(int key) {
        int bucket = key % table.count();
        t.set("hash", key + " mod " + table.count() + " = " + bucket);
        table.probe(bucket);
        return bucket;
    }

    /** Where the key is in the bucket's chain, or -1. */
    private int position(int bucket, int key) {
        for (int i = 0; i < table.size(bucket); i++) {
            if (table.key(bucket, i) == key) {
                return i;
            }
        }
        return -1;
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

    /** The number of keys. */
    public int count() {
        return count;
    }

    /** Copy the values of {@code a} to {@code result}, keeping only the first occurrence of each. */
    public static void unique(TracedArray a, HashSet seen, TracedList result) {
        for (int i = 0; i < a.size(); i++) {
            a.pointer("i", i);
            int value = a.get(i);
            if (seen.add(value)) {
                result.append(value);
                a.mark(i, "path");
            } else {
                a.mark(i, "rejected"); // seen before
            }
        }
        a.pointer("i", -1);
    }

    /** Put the values found in both {@code a} and {@code b} in {@code result}, each one once, in the order of {@code b}. */
    public static void intersection(TracedArray a, TracedArray b, HashSet seen, TracedList result) {
        for (int i = 0; i < a.size(); i++) {
            a.pointer("i", i);
            int value = a.get(i);
            seen.add(value);
        }
        a.pointer("i", -1);
        for (int j = 0; j < b.size(); j++) {
            b.pointer("j", j);
            int value = b.get(j);
            if (seen.remove(value)) { // taken out, so a repeat in b is not reported again
                result.append(value);
                b.mark(j, "path");
            } else {
                b.mark(j, "rejected");
            }
        }
        b.pointer("j", -1);
    }

    public static void run(Json input, Tracer t) {
        TracedArray a = t.array("a", input.get("a"));
        int buckets = input.get("buckets").asInt();
        String task = input.get("task").asString();
        if (task.equals("unique")) {
            HashSet seen = new HashSet(t, buckets);
            unique(a, seen, t.list("result"));
        } else if (task.equals("intersection")) {
            TracedArray b = t.array("b", input.get("b"));
            HashSet seen = new HashSet(t, buckets);
            intersection(a, b, seen, t.list("result"));
        }
    }
}
