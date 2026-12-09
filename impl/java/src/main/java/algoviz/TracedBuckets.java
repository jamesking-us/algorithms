package algoviz;

import java.util.ArrayList;
import java.util.List;

/** The storage of a hash table: numbered buckets, each a list of (key, value) entries. */
public final class TracedBuckets {
    private final Tracer t;
    private final String id;
    private List<List<int[]>> b;

    TracedBuckets(Tracer t, String id, int count, List<String> labels) {
        this.t = t;
        this.id = id;
        this.b = empty(count);
        if (labels == null) {
            t.emit("buckets.new", "id", id, "count", count);
        } else {
            t.emit("buckets.new", "id", id, "count", count, "labels", new ArrayList<Object>(labels));
        }
    }

    private static List<List<int[]>> empty(int count) {
        List<List<int[]>> buckets = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            buckets.add(new ArrayList<>());
        }
        return buckets;
    }

    /** The number of buckets. */
    public int count() {
        return b.size();
    }

    /** The number of entries in a bucket. */
    public int size(int bucket) {
        return b.get(bucket).size();
    }

    /** Record that the bucket is being examined. */
    public void probe(int bucket) {
        t.emit("buckets.probe", "id", id, "bucket", bucket);
    }

    /** The key of entry i in the bucket, recorded as a read. */
    public int key(int bucket, int i) {
        t.emit("buckets.read", "id", id, "bucket", bucket, "i", i);
        return b.get(bucket).get(i)[0];
    }

    /** The key of entry i in the bucket, untraced. */
    public int peekKey(int bucket, int i) {
        return b.get(bucket).get(i)[0];
    }

    /** The value of entry i in the bucket, untraced. */
    public int value(int bucket, int i) {
        return b.get(bucket).get(i)[1];
    }

    /** Add an entry at the end of the bucket. */
    public void put(int bucket, int key) {
        add(bucket, key, null, null);
    }

    public void put(int bucket, int key, int value) {
        add(bucket, key, value, null);
    }

    /** Add an entry that shows {@code label} in place of its key. */
    public void put(int bucket, int key, String label) {
        add(bucket, key, null, label);
    }

    public void put(int bucket, int key, int value, String label) {
        add(bucket, key, value, label);
    }

    private void add(int bucket, int key, Integer value, String label) {
        b.get(bucket).add(new int[] {key, value == null ? 0 : value});
        t.emit("buckets.put", "id", id, "bucket", bucket, "key", key, "value", value, "label", label);
    }

    public void setValue(int bucket, int i, int value) {
        b.get(bucket).get(i)[1] = value;
        t.emit("buckets.value", "id", id, "bucket", bucket, "i", i, "value", value);
    }

    public void remove(int bucket, int i) {
        b.get(bucket).remove(i);
        t.emit("buckets.remove", "id", id, "bucket", bucket, "i", i);
    }

    public void mark(int bucket, String state) {
        t.emit("buckets.mark", "id", id, "bucket", bucket, "state", state);
    }

    /** Replace the table with {@code count} empty buckets. Save the entries first. */
    public void resize(int count) {
        b = empty(count);
        t.emit("buckets.resize", "id", id, "count", count);
    }
}
