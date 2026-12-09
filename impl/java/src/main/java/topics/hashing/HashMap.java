// A hash map with separate chaining, used to count how often each word of a text occurs.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A map from words to counts. An entry stores the word's hash code as its key and the count
 * as its value. The word itself is only the label shown on screen, so entries are compared
 * by hash code.
 */
public final class HashMap {
    private final Tracer t;
    private final TracedBuckets table;
    private int count;

    public HashMap(Tracer t, int buckets) {
        this.t = t;
        this.table = t.buckets("table", buckets);
    }

    /** A number computed from every letter of the word, in order. */
    public static int hashOf(String word) {
        long h = 0;
        for (int k = 0; k < word.length(); k++) {
            // Keep 31 bits, so every language gets the same number. 64-bit arithmetic cannot overflow here.
            h = (h * 31 + word.charAt(k)) & 0x7fffffff;
        }
        return (int) h;
    }

    /** Reduce the hash code to a bucket number and go to that bucket. */
    private int findBucket(String word, int code) {
        int bucket = code % table.count();
        t.set("hash", word + ": " + code + " mod " + table.count() + " = " + bucket);
        table.probe(bucket);
        return bucket;
    }

    /** Where the entry with this hash code is in the bucket's chain, or -1. */
    private int position(int bucket, int code) {
        for (int i = 0; i < table.size(bucket); i++) {
            if (table.key(bucket, i) == code) {
                return i;
            }
        }
        return -1;
    }

    /** The count stored for a word, or null if the word has no entry. */
    public Integer get(String word) {
        int code = hashOf(word);
        int bucket = findBucket(word, code);
        int i = position(bucket, code);
        if (i == -1) {
            t.note("No entry for " + word);
            return null;
        }
        return table.value(bucket, i);
    }

    /** Add one to a word's count, starting a new entry at 1. Returns the new count. */
    public int increment(String word) {
        int code = hashOf(word);
        int bucket = findBucket(word, code);
        int i = position(bucket, code);
        if (i == -1) {
            table.put(bucket, code, 1, word);
            count++;
            return 1;
        }
        int value = table.value(bucket, i) + 1;
        table.setValue(bucket, i, value);
        return value;
    }

    /** Every {hash code, count} pair, bucket by bucket, untraced. */
    public List<int[]> toList() {
        List<int[]> entries = new ArrayList<>();
        for (int bucket = 0; bucket < table.count(); bucket++) {
            for (int i = 0; i < table.size(bucket); i++) {
                entries.add(new int[] {table.peekKey(bucket, i), table.value(bucket, i)});
            }
        }
        return entries;
    }

    /** The number of entries. */
    public int count() {
        return count;
    }

    public static void run(Json input, Tracer t) {
        HashMap counts = new HashMap(t, input.get("buckets").asInt());
        for (String word : input.get("text").asString().split(" ")) {
            if (!word.isEmpty()) {
                counts.increment(word);
            }
        }
        for (Json word : input.get("lookups").asList()) {
            counts.get(word.asString());
        }
    }
}
