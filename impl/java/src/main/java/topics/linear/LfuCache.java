// An LFU cache: when it is full, it evicts the key that has been used least often, and among
// those the one that has gone longest without being used. Every operation takes constant time.
package topics.linear;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * At most {@code capacity} keys with their values, for a capacity of at least 1. Keys and values are integers.
 *
 * <p>A table entry holds a key, its value, how often the key has been used, and the key's node.
 * The traced table shows the first two; the others are kept beside it in {@code usesAt} and {@code nodeAt}.
 *
 * <p>For every number of uses there is a doubly linked list of the keys used that often, from
 * the least to the most recently used. Each list starts with a header node that holds no
 * key, so that linking and unlinking never meet an empty list: {@code newer} links lead from the
 * header down the list and {@code parent} links lead back.
 */
public final class LfuCache {
    private final Tracer t;
    private final int capacity;
    private final TracedBuckets table;
    // usesAt.get(bucket).get(i) and nodeAt.get(bucket).get(i) go with entry i of the bucket.
    private final List<List<Integer>> usesAt = new ArrayList<>();
    private final List<List<TracedNode>> nodeAt = new ArrayList<>();
    private final TracedNodes nodes;
    private final List<TracedNode> headers = new ArrayList<>(); // headers.get(u - 1) starts the list of the keys used u times
    private final List<TracedNode> last = new ArrayList<>(); // last.get(u - 1) ends that list: its header, while the list is empty
    private int least; // the smallest number of uses of any key in the cache
    private int size;

    public LfuCache(Tracer t, int capacity, int buckets) {
        this.t = t;
        this.capacity = capacity;
        this.table = t.buckets("table", buckets);
        for (int bucket = 0; bucket < buckets; bucket++) {
            usesAt.add(new ArrayList<>());
            nodeAt.add(new ArrayList<>());
        }
        this.nodes = t.nodes("lists", "tree");
        addList();
    }

    /** Start the list for one more use than the longest-used key has had so far. */
    private void addList() {
        int uses = headers.size() + 1;
        TracedNode header = nodes.create(uses, "×" + uses);
        headers.add(header);
        last.add(header);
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

    /** The value cached for a key, or null. A hit counts as one more use of the key. */
    public Integer get(int key) {
        int bucket = findBucket(key);
        int i = position(bucket, key);
        if (i == -1) {
            t.note("Miss: " + key + " is not in the cache");
            return null;
        }
        use(bucket, i);
        return table.value(bucket, i);
    }

    /** Cache a value for a key. Changing the value of a cached key counts as a use of it. */
    public void put(int key, int value) {
        int bucket = findBucket(key);
        int i = position(bucket, key);
        if (i != -1) {
            table.setValue(bucket, i, value);
            use(bucket, i);
            return;
        }
        if (size == capacity) {
            evict(); // before the new key goes in: with its single use, it would be the victim itself
        }
        table.put(bucket, key, value);
        TracedNode node = nodes.create(key);
        usesAt.get(bucket).add(1);
        nodeAt.get(bucket).add(node);
        append(node, 1);
        setLeast(1);
        size++;
    }

    /** Count one more use of an entry: move its node to the end of the next list. */
    private void use(int bucket, int i) {
        TracedNode node = nodeAt.get(bucket).get(i);
        int uses = usesAt.get(bucket).get(i);
        TracedNode before = node.parent();
        TracedNode after = node.child("newer");
        if (uses == headers.size()) {
            addList();
        }
        append(node, uses + 1); // join the next list first, then close the gap in the old one
        closeGap(before, after, uses);
        if (after != null) {
            node.setChild("newer", null);
        }
        usesAt.get(bucket).set(i, uses + 1);
        if (uses == least && last.get(uses - 1) == headers.get(uses - 1)) {
            setLeast(uses + 1); // that was the last of the least used keys
        }
    }

    /** Remember the smallest number of uses of any key. */
    private void setLeast(int uses) {
        if (uses != least) {
            least = uses;
            t.set("least uses", uses);
        }
    }

    /** Link a node in at the end of the list for {@code uses}: it is the most recently used key there. */
    private void append(TracedNode node, int uses) {
        TracedNode end = last.get(uses - 1);
        end.setChild("newer", node);
        node.setParent(end);
        last.set(uses - 1, node);
    }

    /** Join the two neighbours of a node that leaves the list for {@code uses}. Nothing is searched for. */
    private void closeGap(TracedNode before, TracedNode after, int uses) {
        before.setChild("newer", after);
        if (after == null) {
            last.set(uses - 1, before);
        } else {
            after.setParent(before);
        }
    }

    /** Drop the first key of the list for the smallest number of uses. */
    private void evict() {
        t.note("The cache is full: of the keys used least often, evict the least recently used");
        TracedNode node = headers.get(least - 1).child("newer");
        node.mark("rejected");
        int key = node.value();
        int bucket = findBucket(key);
        int i = position(bucket, key);
        table.remove(bucket, i);
        usesAt.get(bucket).remove(i);
        nodeAt.get(bucket).remove(i);
        closeGap(headers.get(least - 1), node.child("newer"), least);
        nodes.free(node);
        size--;
    }

    /** For each number of uses from 1 up, its keys from least to most recently used. Untraced. */
    public List<List<Integer>> keysByUse() {
        List<List<Integer>> lists = new ArrayList<>();
        for (TracedNode header : headers) {
            List<Integer> keys = new ArrayList<>();
            for (TracedNode node = header.child("newer"); node != null; node = node.child("newer")) {
                keys.add(node.peek());
            }
            lists.add(keys);
        }
        return lists;
    }

    /** Every {key, value} pair in the table, bucket by bucket, untraced. */
    public List<int[]> items() {
        List<int[]> items = new ArrayList<>();
        for (int bucket = 0; bucket < table.count(); bucket++) {
            for (int i = 0; i < table.size(bucket); i++) {
                items.add(new int[] {table.peekKey(bucket, i), table.value(bucket, i)});
            }
        }
        return items;
    }

    /** The number of keys in the cache. */
    public int size() {
        return size;
    }

    public static void run(Json input, Tracer t) {
        LfuCache cache = new LfuCache(t, input.get("capacity").asInt(), input.get("buckets").asInt());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int key = operation.get(1).asInt();
            if (name.equals("get")) {
                cache.get(key);
            } else if (name.equals("put")) {
                cache.put(key, operation.get(2).asInt());
            }
        }
    }
}
