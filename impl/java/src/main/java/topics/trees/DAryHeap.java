// A d-ary min-heap: a complete tree in an array in which every node has up to d children.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * A min-heap of integers with a fixed capacity. The children of items[i] are items[d*i+1] to
 * items[d*i+d].
 *
 * <p>The array is the heap. The tree below it draws the same values in the same places, so that the
 * shape is visible: node i of the tree always shows items[i].
 */
public final class DAryHeap {
    private final Tracer t;
    private final int d;
    private final int capacity;
    private final TracedArray items;
    private final TracedNodes tree;
    private final List<TracedNode> shown = new ArrayList<>(); // the tree node that shows each slot
    private int size;

    /** Start with the given values, in any order, and arrange them as a heap. */
    public DAryHeap(Tracer t, int d, int capacity, int[] values) {
        this.t = t;
        this.d = d;
        this.capacity = capacity;
        this.size = values.length;
        this.items = t.array("items", Arrays.copyOf(values, capacity));
        this.tree = t.nodes("tree", "tree");
        items.extent(size, capacity);
        items.range("heap", 0, size - 1);
        for (int i = 0; i < size; i++) {
            grow(i);
        }
        showSize();
        if (size > 1) {
            heapify();
        }
    }

    private int parent(int i) {
        return (i - 1) / d;
    }

    private int firstChild(int i) {
        return d * i + 1;
    }

    /** Floyd's construction: sift down every parent, from the last one back to the root. */
    private void heapify() {
        t.note("Heapify: sift down every parent, from the last one back to the root");
        for (int i = parent(size - 1); i >= 0; i--) {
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
        grow(size);
        size++;
        items.range("heap", 0, size - 1);
        showSize();
        siftUp(size - 1);
        return true;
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
            exchange(0, last); // the last leaf takes the root's place
        }
        size--;
        items.extent(size, capacity);
        items.range("heap", 0, size - 1);
        shrink(last);
        showSize();
        siftDown(0);
        return smallest;
    }

    /** Let items[i] rise while it is smaller than its parent. */
    private void siftUp(int i) {
        while (i > 0) {
            int parent = parent(i);
            if (!items.less(i, parent)) {
                break;
            }
            exchange(i, parent);
            i = parent;
        }
    }

    /** Let items[i] sink until none of its children is smaller. Finding the smallest child takes d - 1 comparisons. */
    private void siftDown(int i) {
        while (firstChild(i) < size) {
            int first = firstChild(i);
            int last = Math.min(first + d, size) - 1;
            items.range("children", first, last);
            int best = first;
            for (int child = first + 1; child <= last; child++) {
                if (items.less(child, best)) {
                    best = child;
                }
            }
            if (!items.less(best, i)) {
                break;
            }
            exchange(i, best);
            i = best;
        }
        items.range("children", 1, 0);
    }

    /** Swap two slots of the array, and the two values the tree shows for them. */
    private void exchange(int i, int j) {
        items.swap(i, j);
        shown.get(i).setValue(items.peek(i));
        shown.get(j).setValue(items.peek(j));
    }

    /** Draw slot i in the tree, as the last child of its parent. */
    private void grow(int i) {
        TracedNode node = tree.create(items.peek(i));
        node.note("[" + i + "]");
        shown.add(node);
        if (i > 0) {
            TracedNode above = shown.get(parent(i));
            List<TracedNode> children = above.children();
            children.add(node);
            above.setChildren(children);
        }
    }

    /** Take slot i, the last one, out of the tree. */
    private void shrink(int i) {
        TracedNode node = shown.remove(shown.size() - 1);
        if (i > 0) {
            TracedNode above = shown.get(parent(i));
            List<TracedNode> children = above.children();
            children.remove(children.size() - 1);
            above.setChildren(children);
        }
        tree.free(node);
    }

    /** The size, and the number of levels the tree needs for it. */
    private void showSize() {
        t.set("size", size);
        int levels = 0;
        int full = 0; // how many slots the first `levels` levels hold
        int width = 1;
        while (full < size) {
            full += width;
            width *= d;
            levels++;
        }
        t.set("levels", levels);
    }

    public static void run(Json input, Tracer t) {
        int d = input.get("d").asInt();
        t.set("d", d);
        DAryHeap heap = new DAryHeap(t, d, input.get("capacity").asInt(), input.get("values").asIntArray());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            if (name.equals("insert")) {
                heap.insert(operation.get(1).asInt());
            } else if (name.equals("extract_min")) {
                heap.extractMin();
            }
        }
    }
}
