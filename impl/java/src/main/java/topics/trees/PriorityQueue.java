// A priority queue: items wait with a priority, and the one whose priority comes first is the next out.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * Items, numbered from 0, each waiting with a priority, on a binary heap of fixed capacity.
 *
 * <p>Slot i of the heap holds priority[i] and, beside it, the item it belongs to, itemAt[i].
 * position[item] is the slot an item is in, or -1: it is what lets changePriority find an item.
 */
public final class PriorityQueue {
    /** An item and the priority it waits with. */
    public record Entry(int item, int priority) {
        @Override
        public String toString() {
            return "item " + item + ", priority " + priority;
        }
    }

    private final Tracer t;
    private final int capacity;
    private final boolean highestFirst;
    private final TracedArray priority;
    private final int[] itemAt;
    private final TracedArray position;
    private int size = 0;

    /** An empty queue for items 0..itemLimit-1. The highest priority is served first, or the lowest. */
    public PriorityQueue(Tracer t, int capacity, boolean highestFirst, int itemLimit) {
        this.t = t;
        this.capacity = capacity;
        this.highestFirst = highestFirst;
        priority = t.array("priority", new int[capacity], "heap");
        itemAt = new int[capacity];
        int[] nowhere = new int[itemLimit];
        Arrays.fill(nowhere, -1);
        position = t.array("position", nowhere);
        priority.range("heap", 0, -1);
        t.set("size", size);
    }

    public int size() {
        return size;
    }

    /** Add an item that is not in the queue. Refused when the queue is full. */
    public boolean push(int item, int newPriority) {
        if (size == capacity) {
            t.note("The queue is full: push refused");
            return false;
        }
        int slot = size;
        priority.set(slot, newPriority);
        itemAt[slot] = item;
        position.set(item, slot);
        size++;
        priority.range("heap", 0, size - 1);
        t.set("size", size);
        siftUp(slot);
        return true;
    }

    /** The item that would be served next and its priority, or null if the queue is empty. */
    public Entry peek() {
        if (size == 0) {
            t.note("The queue is empty: nothing to peek at");
            return null;
        }
        Entry first = new Entry(itemAt[0], priority.get(0));
        t.set("first", first.toString());
        return first;
    }

    /** Remove and return the item that is served next and its priority, or null if the queue is empty. */
    public Entry pop() {
        if (size == 0) {
            t.note("The queue is empty: pop refused");
            return null;
        }
        Entry first = new Entry(itemAt[0], priority.get(0));
        t.set("popped", first.toString());
        int last = size - 1;
        if (last > 0) {
            swap(0, last); // the last leaf takes the root's place
        }
        size--;
        priority.range("heap", 0, size - 1);
        priority.set(last, 0);
        position.set(first.item(), -1);
        t.set("size", size);
        siftDown(0);
        return first;
    }

    /** Give a waiting item a new priority and move it to where it now belongs. */
    public boolean changePriority(int item, int newPriority) {
        int slot = 0 <= item && item < position.size() ? position.get(item) : -1;
        if (slot == -1) {
            t.note("Item " + item + " is not in the queue: nothing changes");
            return false;
        }
        int old = priority.get(slot);
        priority.set(slot, newPriority);
        if ((newPriority > old) == highestFirst) {
            siftUp(slot); // it is now served sooner than before
        } else {
            siftDown(slot);
        }
        return true;
    }

    /** Is the priority in slot i served before the one in slot j? */
    private boolean before(int i, int j) {
        if (highestFirst) {
            return priority.less(j, i);
        }
        return priority.less(i, j);
    }

    /** Exchange two slots: the priorities, the items beside them, and the items' recorded positions. */
    private void swap(int i, int j) {
        priority.swap(i, j);
        int item = itemAt[i];
        itemAt[i] = itemAt[j];
        itemAt[j] = item;
        position.set(itemAt[i], i);
        position.set(itemAt[j], j);
    }

    /** Let slot i rise while it is served before its parent. */
    private void siftUp(int i) {
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (!before(i, parent)) {
                break;
            }
            swap(i, parent);
            i = parent;
        }
    }

    /** Let slot i sink until neither child is served before it. */
    private void siftDown(int i) {
        while (2 * i + 1 < size) {
            int child = 2 * i + 1;
            if (child + 1 < size && before(child + 1, child)) {
                child++; // the child that is served first
            }
            if (!before(child, i)) {
                break;
            }
            swap(i, child);
            i = child;
        }
    }

    /** The waiting entries in heap order, untraced. */
    public List<Entry> toList() {
        int[] priorities = priority.toArray();
        List<Entry> entries = new ArrayList<>();
        for (int slot = 0; slot < size; slot++) {
            entries.add(new Entry(itemAt[slot], priorities[slot]));
        }
        return entries;
    }

    /** Merge sorted lists into one: keep the head of every list in a queue and always take the smallest. */
    public static int[] mergeSorted(int[][] lists, Tracer t) {
        int[] starts = new int[lists.length]; // where each list begins in the row that shows them end to end
        int total = 0;
        for (int k = 0; k < lists.length; k++) {
            starts[k] = total;
            total += lists[k].length;
        }
        int[] row = new int[total];
        for (int k = 0; k < lists.length; k++) {
            System.arraycopy(lists[k], 0, row, starts[k], lists[k].length);
        }
        TracedArray source = t.array("lists", row);
        for (int k = 0; k < lists.length; k++) {
            if (lists[k].length > 0) {
                source.range("list " + k, starts[k], starts[k] + lists[k].length - 1);
            }
        }
        PriorityQueue queue = new PriorityQueue(t, lists.length, false, lists.length);
        TracedList merged = t.list("merged");
        int[] taken = new int[lists.length]; // how many values have been taken from each list
        for (int k = 0; k < lists.length; k++) {
            if (lists[k].length > 0) {
                int head = source.get(starts[k]);
                source.mark(starts[k], "active");
                queue.push(k, head);
            }
        }
        while (queue.size() > 0) {
            Entry smallest = queue.pop();
            int k = smallest.item();
            int at = starts[k] + taken[k]; // where the value just taken sits in the row
            source.mark(at, "path");
            merged.append(smallest.priority());
            taken[k]++;
            if (taken[k] < lists[k].length) {
                int head = source.get(at + 1); // the next head of the same list
                source.mark(at + 1, "active");
                queue.push(k, head);
            }
        }
        return merged.toArray();
    }

    public static void run(Json input, Tracer t) {
        if (input.has("lists")) {
            List<Json> given = input.get("lists").asList();
            int[][] lists = new int[given.size()][];
            for (int k = 0; k < lists.length; k++) {
                lists[k] = given.get(k).asIntArray();
            }
            mergeSorted(lists, t);
            return;
        }
        List<Json> operations = input.get("operations").asList();
        int pushes = 0;
        for (Json operation : operations) {
            if (operation.get(0).asString().equals("push")) {
                pushes++;
            }
        }
        boolean highestFirst = input.get("first").asString().equals("highest");
        PriorityQueue queue = new PriorityQueue(t, input.get("capacity").asInt(), highestFirst, pushes);
        int nextItem = 0; // each push gets the next item number, like a ticket
        for (Json operation : operations) {
            String name = operation.get(0).asString();
            switch (name) {
                case "push" -> {
                    queue.push(nextItem, operation.get(1).asInt());
                    nextItem++;
                }
                case "pop" -> queue.pop();
                case "peek" -> queue.peek();
                case "change_priority" -> queue.changePriority(operation.get(1).asInt(), operation.get(2).asInt());
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
