// A min-max heap: a binary heap whose levels alternate between min and max, so that both the smallest and the largest value are at hand.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.Arrays;

/**
 * A min-max heap of integers with a fixed capacity, stored as a binary heap is.
 *
 * <p>Every value on a min level (depth 0, 2, 4...) is the smallest in its subtree; every value on
 * a max level (depth 1, 3, 5...) is the largest in its subtree. So the smallest value is the root
 * and the largest is one of the root's two children.
 */
public final class MinMaxHeap {
    private final Tracer t;
    private final int capacity;
    private final TracedArray items;
    private int size;

    public MinMaxHeap(Tracer t, int capacity) {
        this.t = t;
        this.capacity = capacity;
        items = t.array("items", new int[capacity], "heap");
        items.range("heap", 0, -1);
        t.set("size", 0);
    }

    /** Whether items[i] is on a min level: the root's level, then every second level below it. */
    public static boolean isMinLevel(int i) {
        int level = 0;
        while (i > 0) {
            i = (i - 1) / 2;
            level++;
        }
        return level % 2 == 0;
    }

    /** Add a value in the next free slot and let it rise among the min or the max levels. Refused when full. */
    public boolean insert(int value) {
        if (size == capacity) {
            t.note("The heap is full: insert refused");
            return false;
        }
        int i = size;
        items.set(i, value);
        size++;
        items.range("heap", 0, size - 1);
        t.set("size", size);
        pushUp(i);
        return true;
    }

    /** Compare the new value with its parent once to learn which kind of level it belongs to, then climb by grandparents. */
    private void pushUp(int i) {
        if (i == 0) {
            return;
        }
        int parent = (i - 1) / 2;
        if (isMinLevel(i)) {
            if (items.less(parent, i)) {
                t.note("Larger than its parent, a max node: swap, then climb the max levels by grandparents");
                items.swap(i, parent);
                pushUpMax(parent);
            } else {
                t.note("Not larger than its parent, a max node: climb the min levels by grandparents");
                pushUpMin(i);
            }
        } else {
            if (items.less(i, parent)) {
                t.note("Smaller than its parent, a min node: swap, then climb the min levels by grandparents");
                items.swap(i, parent);
                pushUpMin(parent);
            } else {
                t.note("Not smaller than its parent, a min node: climb the max levels by grandparents");
                pushUpMax(i);
            }
        }
    }

    /** Rise two levels at a time while smaller than the grandparent. */
    private void pushUpMin(int i) {
        while (i > 2) {
            int grandparent = ((i - 1) / 2 - 1) / 2;
            if (!items.less(i, grandparent)) {
                break;
            }
            items.swap(i, grandparent);
            i = grandparent;
        }
    }

    /** Rise two levels at a time while larger than the grandparent. */
    private void pushUpMax(int i) {
        while (i > 2) {
            int grandparent = ((i - 1) / 2 - 1) / 2;
            if (!items.less(grandparent, i)) {
                break;
            }
            items.swap(i, grandparent);
            i = grandparent;
        }
    }

    /** Remove and return the smallest value, the root; null if the heap is empty. */
    public Integer deleteMin() {
        if (size == 0) {
            t.note("The heap is empty: delete_min refused");
            return null;
        }
        t.note("The smallest value is the root");
        return removeAt(0, "min");
    }

    /** Remove and return the largest value, the larger child of the root; null if the heap is empty. */
    public Integer deleteMax() {
        if (size == 0) {
            t.note("The heap is empty: delete_max refused");
            return null;
        }
        int at = 0;
        if (size == 2) {
            at = 1;
        } else if (size > 2) {
            at = items.less(1, 2) ? 2 : 1;
        }
        t.note(at > 0 ? "The largest value is the larger child of the root" : "One value: it is the largest too");
        return removeAt(at, "max");
    }

    /** Take items[at] out: the last leaf takes its place and sinks. */
    private int removeAt(int at, String which) {
        items.mark(at, "target");
        int removed = items.get(at);
        t.set(which, removed);
        int last = size - 1;
        if (at != last) {
            items.swap(at, last); // the last leaf takes the removed value's place
        }
        size--;
        items.range("heap", 0, size - 1);
        items.set(last, 0);
        items.mark(at, "idle");
        t.set("size", size);
        if (at < size) {
            pushDown(at);
        }
        return removed;
    }

    private void pushDown(int i) {
        if (isMinLevel(i)) {
            pushDownMin(i);
        } else {
            pushDownMax(i);
        }
    }

    /** Sink on the min levels: swap with the smallest child or grandchild while it is smaller. */
    private void pushDownMin(int i) {
        while (2 * i + 1 < size) {
            int m = extremeBelow(i, true);
            if (m > 2 * i + 2) { // a grandchild
                if (!items.less(m, i)) {
                    break;
                }
                items.swap(m, i);
                int parent = (m - 1) / 2;
                if (items.less(parent, m)) { // it may now be larger than the max level between them
                    items.swap(m, parent);
                }
                i = m;
            } else { // a child, on a max level: the value has no grandchildren to pass
                if (items.less(m, i)) {
                    items.swap(m, i);
                }
                break;
            }
        }
    }

    /** Sink on the max levels: swap with the largest child or grandchild while it is larger. */
    private void pushDownMax(int i) {
        while (2 * i + 1 < size) {
            int m = extremeBelow(i, false);
            if (m > 2 * i + 2) { // a grandchild
                if (!items.less(i, m)) {
                    break;
                }
                items.swap(m, i);
                int parent = (m - 1) / 2;
                if (items.less(m, parent)) { // it may now be smaller than the min level between them
                    items.swap(m, parent);
                }
                i = m;
            } else { // a child, on a min level
                if (items.less(i, m)) {
                    items.swap(m, i);
                }
                break;
            }
        }
    }

    /** The index of the smallest (or largest) of the children and grandchildren of items[i]. */
    private int extremeBelow(int i, boolean smallest) {
        int firstChild = 2 * i + 1;
        int[] candidates = {firstChild + 1, 2 * firstChild + 1, 2 * firstChild + 2, 2 * firstChild + 3, 2 * firstChild + 4};
        int best = firstChild;
        for (int c : candidates) {
            if (c >= size) {
                break;
            }
            if (smallest ? items.less(c, best) : items.less(best, c)) {
                best = c;
            }
        }
        return best;
    }

    /** The values in array order, untraced. */
    public int[] toArray() {
        return Arrays.copyOf(items.toArray(), size);
    }

    private static void apply(MinMaxHeap heap, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "insert" -> heap.insert(operation.get(1).asInt());
            case "delete_min" -> heap.deleteMin();
            case "delete_max" -> heap.deleteMax();
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        MinMaxHeap heap = new MinMaxHeap(t, input.get("capacity").asInt());
        for (Json operation : input.get("operations").asList()) {
            apply(heap, operation);
        }
    }
}
