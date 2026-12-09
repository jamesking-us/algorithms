// An LRU cache: a hash table finds a key at once, and a doubly linked list keeps the keys
// in order of use, so the least recently used one can be evicted when the cache is full.
package topics.linear;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * At most {@code capacity} keys with their values. Keys and values are integers.
 *
 * <p>A table entry holds a key, its value and the key's node in the list. The traced table
 * shows the first two; the nodes are kept beside it in {@code nodeAt}.
 */
public final class LruCache {
    private final Tracer t;
    private final int capacity;
    private final TracedBuckets table;
    private final List<List<TracedNode>> nodeAt = new ArrayList<>(); // nodeAt.get(bucket).get(i) goes with entry i
    private final TracedNodes nodes;
    private TracedNode head; // the most recently used key
    private TracedNode tail; // the least recently used key
    private int size;

    public LruCache(Tracer t, int capacity, int buckets) {
        this.t = t;
        this.capacity = capacity;
        this.table = t.buckets("table", buckets);
        for (int bucket = 0; bucket < buckets; bucket++) {
            nodeAt.add(new ArrayList<>());
        }
        this.nodes = t.nodes("list", "list");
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

    /** The value cached for a key, or null. A hit makes the key the most recently used. */
    public Integer get(int key) {
        int bucket = findBucket(key);
        int i = position(bucket, key);
        if (i == -1) {
            t.note("Miss: " + key + " is not in the cache");
            return null;
        }
        moveToFront(nodeAt.get(bucket).get(i));
        return table.value(bucket, i);
    }

    /** Cache a value for a key, making the key the most recently used. */
    public void put(int key, int value) {
        int bucket = findBucket(key);
        int i = position(bucket, key);
        if (i != -1) {
            table.setValue(bucket, i, value);
            moveToFront(nodeAt.get(bucket).get(i));
            return;
        }
        table.put(bucket, key, value);
        TracedNode node = nodes.create(key);
        nodeAt.get(bucket).add(node);
        pushFront(node);
        size++;
        if (size > capacity) {
            evict();
        }
    }

    /** Link a new node in before the head. */
    private void pushFront(TracedNode node) {
        if (head == null) {
            tail = node;
            nodes.pointer("tail", tail);
        } else {
            node.setNext(head);
            head.setPrev(node);
        }
        head = node;
        nodes.pointer("head", head);
    }

    /** Unlink a node from where it is and link it in before the head. Nothing is searched for. */
    private void moveToFront(TracedNode node) {
        if (node == head) {
            return;
        }
        TracedNode before = node.prev();
        TracedNode after = node.next();
        before.setNext(after);
        if (after == null) {
            tail = before;
            nodes.pointer("tail", tail);
        } else {
            after.setPrev(before);
        }
        node.setPrev(null);
        node.setNext(head);
        head.setPrev(node);
        head = node;
        nodes.pointer("head", head);
    }

    /** Drop the least recently used key: the one in the tail node. */
    private void evict() {
        t.note("One key too many: evict the least recently used, at the tail");
        TracedNode node = tail;
        int key = node.value();
        int bucket = findBucket(key);
        int i = position(bucket, key);
        table.remove(bucket, i);
        nodeAt.get(bucket).remove(i);
        tail = node.prev();
        nodes.pointer("tail", tail);
        if (tail == null) {
            head = null;
            nodes.pointer("head", head);
        } else {
            tail.setNext(null);
        }
        nodes.free(node);
        size--;
    }

    /** The keys from most to least recently used, untraced. */
    public List<Integer> keys() {
        List<Integer> keys = new ArrayList<>();
        for (TracedNode node = head; node != null; node = node.next()) {
            keys.add(node.peek());
        }
        return keys;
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
        LruCache cache = new LruCache(t, input.get("capacity").asInt(), input.get("buckets").asInt());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            switch (name) {
                case "get" -> cache.get(operation.get(1).asInt());
                case "put" -> cache.put(operation.get(1).asInt(), operation.get(2).asInt());
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
