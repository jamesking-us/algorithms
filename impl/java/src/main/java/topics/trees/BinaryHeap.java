// A binary min-heap: a complete binary tree in an array, with the smallest value at the root.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.Arrays;

/** A min-heap of integers with a fixed capacity. The children of items[i] are items[2i+1] and items[2i+2]. */
public final class BinaryHeap {
    private final Tracer t;
    private final int capacity;
    private final TracedArray items;
    private int size;

    /** Start with the given values, in any order, and arrange them as a heap. */
    public BinaryHeap(Tracer t, int capacity, int[] values) {
        this.t = t;
        this.capacity = capacity;
        size = values.length;
        items = t.array("items", Arrays.copyOf(values, capacity), "heap");
        items.range("heap", 0, size - 1);
        t.set("size", size);
        if (size > 1) {
            heapify();
        }
    }

    /** Floyd's construction: sift down every parent, from the last one back to the root. */
    private void heapify() {
        t.note("Heapify: sift down every parent, from the last one back to the root");
        for (int i = size / 2 - 1; i >= 0; i--) {
            siftDown(i);
        }
    }

    /** Add a value in the next free slot and let it rise. Refused when the heap is full. */
    public boolean insert(int value) {
        if (size == capacity) {
            t.note("The heap is full: insert refused");
            return false;
        }
        items.set(size, value);
        size++;
        items.range("heap", 0, size - 1);
        t.set("size", size);
        siftUp(size - 1);
        return true;
    }

    /** The smallest value, which stays in the heap, or null if the heap is empty. */
    public Integer peek() {
        if (size == 0) {
            t.note("The heap is empty: nothing to peek at");
            return null;
        }
        return items.get(0);
    }

    /** Remove and return the smallest value, or null if the heap is empty. */
    public Integer extractMin() {
        if (size == 0) {
            t.note("The heap is empty: extract_min refused");
            return null;
        }
        int smallest = items.get(0);
        t.set("extracted", smallest);
        int last = size - 1;
        if (last > 0) {
            items.swap(0, last); // the last leaf takes the root's place
        }
        size--;
        items.range("heap", 0, size - 1);
        items.set(last, 0);
        t.set("size", size);
        siftDown(0);
        return smallest;
    }

    /** Let items[i] rise while it is smaller than its parent, items[(i-1)/2]. */
    private void siftUp(int i) {
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (!items.less(i, parent)) {
                break;
            }
            items.swap(i, parent);
            i = parent;
        }
    }

    /** Let items[i] sink until neither child is smaller. */
    private void siftDown(int i) {
        while (2 * i + 1 < size) {
            int child = 2 * i + 1;
            if (child + 1 < size && items.less(child + 1, child)) {
                child++; // the smaller of the two children
            }
            if (!items.less(child, i)) {
                break;
            }
            items.swap(i, child);
            i = child;
        }
    }

    /** The values in array order, untraced. */
    public int[] toArray() {
        return Arrays.copyOf(items.toArray(), size);
    }

    private static void apply(BinaryHeap heap, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "insert" -> heap.insert(operation.get(1).asInt());
            case "extract_min" -> heap.extractMin();
            case "peek" -> heap.peek();
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        BinaryHeap heap = new BinaryHeap(t, input.get("capacity").asInt(), input.get("values").asIntArray());
        for (Json operation : input.get("operations").asList()) {
            apply(heap, operation);
        }
    }
}
