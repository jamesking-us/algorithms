// A static array: a block of slots of fixed capacity, of which the first `size` hold values.
package topics.linear;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class StaticArray {
    private final Tracer t;
    private final TracedArray items;
    private int size;

    public StaticArray(Tracer t, int capacity, int[] values) {
        this.t = t;
        items = t.array("items", Arrays.copyOf(values, capacity));
        size = values.length;
        items.range("in use", 0, size - 1);
        t.set("size", size);
    }

    /** Return the value at an index, or null if no value is there. One step, wherever it is. */
    public Integer get(int index) {
        if (index < 0 || index >= size) {
            t.note("Index " + index + " is out of range: get refused");
            return null;
        }
        return items.get(index);
    }

    /** Insert a value at an index. Every value from there on moves one slot right. */
    public boolean insert(int index, int value) {
        if (size == items.size()) {
            t.note("The array is full: insert refused");
            return false;
        }
        if (index < 0 || index > size) {
            t.note("Index " + index + " is out of range: insert refused");
            return false;
        }
        items.pointer("index", index);
        for (int i = size; i > index; i--) { // from the right, so nothing is overwritten
            int moved = items.get(i - 1);
            items.set(i, moved);
        }
        items.set(index, value);
        size++;
        items.range("in use", 0, size - 1);
        t.set("size", size);
        items.pointer("index", -1);
        return true;
    }

    /** Remove the value at an index and return it. Every value after it moves one slot left. */
    public Integer remove(int index) {
        if (index < 0 || index >= size) {
            t.note("Index " + index + " is out of range: remove refused");
            return null;
        }
        items.pointer("index", index);
        int removed = items.get(index);
        for (int i = index; i < size - 1; i++) {
            int moved = items.get(i + 1);
            items.set(i, moved);
        }
        size--; // the last slot keeps its old value, but it is no longer in use
        items.range("in use", 0, size - 1);
        t.set("size", size);
        items.pointer("index", -1);
        return removed;
    }

    /** The values in use, in order, untraced. */
    public List<Integer> toList() {
        int[] slots = items.toArray();
        List<Integer> values = new ArrayList<>();
        for (int i = 0; i < size; i++) {
            values.add(slots[i]);
        }
        return values;
    }

    private static void apply(StaticArray array, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "get" -> array.get(operation.get(1).asInt());
            case "insert" -> array.insert(operation.get(1).asInt(), operation.get(2).asInt());
            case "remove" -> array.remove(operation.get(1).asInt());
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        StaticArray array = new StaticArray(t, input.get("capacity").asInt(), input.get("values").asIntArray());
        for (Json operation : input.get("operations").asList()) {
            apply(array, operation);
        }
    }
}
