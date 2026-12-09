// Dynamic array: an array that grows by moving into a larger block when its block is full.
package topics.linear;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** Values in one contiguous block of memory, with spare slots at the end for values still to come. */
public final class DynamicArray {
    private final Tracer t;
    // Two regions of memory. The values live in one of them; a move copies them to the other.
    private final TracedArray[] blocks;
    private int current;
    private int size;
    private int capacity;
    private final int factor; // multiply the capacity by this when full; 0 to add a fixed number of slots instead
    private final int add;
    private final int shrinkAt; // halve the block when only one slot in this many is used; 0 for never
    private int copies;

    public DynamicArray(Tracer t, int capacity, int factor, int add, int shrinkAt, int largest) {
        this.t = t;
        this.blocks = new TracedArray[] {t.array("block A", new int[largest]), t.array("block B", new int[largest])};
        this.capacity = capacity;
        this.factor = factor;
        this.add = add;
        this.shrinkAt = shrinkAt;
        blocks[0].extent(0, capacity);
        blocks[1].extent(0, 0);
    }

    /** Add a value at the end. Usually one write; now and then a move first. */
    public void append(int value) {
        if (size == capacity) {
            t.note("The block is full: " + size + " of " + capacity + " slots");
            move(factor > 0 ? capacity * factor : capacity + add);
        }
        blocks[current].set(size, value);
        size++;
        t.set("size", size);
    }

    /** Remove and return the last value. */
    public int pop() {
        TracedArray block = blocks[current];
        size--;
        int value = block.get(size);
        block.extent(size, capacity);
        t.set("size", size);
        if (shrinkAt > 0 && capacity > 1 && size * shrinkAt <= capacity) {
            t.note("Only " + size + " of " + capacity + " slots are used: move to a smaller block");
            move(capacity / 2);
        }
        return value;
    }

    /** The value at position {@code i}: one read, wherever {@code i} is. */
    public int get(int i) {
        return blocks[current].get(i);
    }

    public int size() {
        return size;
    }

    /** Allocate a block with the new capacity, copy every value across, and free the old block. */
    private void move(int capacity) {
        TracedArray oldBlock = blocks[current];
        TracedArray newBlock = blocks[1 - current];
        newBlock.extent(0, capacity);
        for (int i = 0; i < size; i++) {
            newBlock.set(i, oldBlock.get(i));
        }
        copies += size;
        oldBlock.extent(0, 0);
        current = 1 - current;
        this.capacity = capacity;
        t.set("capacity", capacity);
        t.set("copies", copies);
    }

    /** The values in order, untraced. */
    public List<Integer> toList() {
        List<Integer> values = new ArrayList<>();
        for (int i = 0; i < size; i++) {
            values.add(blocks[current].peek(i));
        }
        return values;
    }

    /** The largest block the operations will need, found by counting without storing anything. */
    public static int largestCapacity(Json operations, int capacity, int factor, int add, int shrinkAt) {
        int size = 0;
        int largest = capacity;
        for (Json operation : operations.asList()) {
            String name = operation.get(0).asString();
            if (name.equals("append")) {
                if (size == capacity) {
                    capacity = factor > 0 ? capacity * factor : capacity + add;
                    largest = Math.max(largest, capacity);
                }
                size++;
            } else if (name.equals("pop") && size > 0) {
                size--;
                if (shrinkAt > 0 && capacity > 1 && size * shrinkAt <= capacity) {
                    capacity /= 2;
                }
            }
        }
        return largest;
    }

    public static void run(Json input, Tracer t) {
        int capacity = input.get("capacity").asInt();
        int factor = input.get("factor").asInt();
        int add = input.get("add").asInt();
        int shrinkAt = input.get("shrink_at").asInt();
        Json operations = input.get("operations");
        int largest = largestCapacity(operations, capacity, factor, add, shrinkAt);
        DynamicArray items = new DynamicArray(t, capacity, factor, add, shrinkAt, largest);
        t.set("size", 0);
        t.set("capacity", capacity);
        t.set("copies", 0);
        for (Json operation : operations.asList()) {
            String name = operation.get(0).asString();
            if (name.equals("append")) {
                items.append(operation.get(1).asInt());
            } else if (name.equals("pop")) {
                if (items.size() > 0) {
                    items.pop();
                }
            } else if (operation.get(1).asInt() < items.size()) {
                items.get(operation.get(1).asInt());
            }
        }
    }
}
