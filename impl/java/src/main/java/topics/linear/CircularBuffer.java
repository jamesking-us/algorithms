// A circular buffer: a queue in a fixed array whose two ends wrap around to the start.
package topics.linear;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class CircularBuffer {
    private final Tracer t;
    private final int capacity;
    private final TracedArray items;
    private int head = 0; // index of the oldest value: the next to leave
    private int tail = 0; // index of the slot the next value goes into
    private int count = 0;

    public CircularBuffer(Tracer t, int capacity) {
        this.t = t;
        this.capacity = capacity;
        items = t.array("items", new int[capacity]);
        items.pointer("head", head);
        items.pointer("tail", tail);
        t.set("count", count);
    }

    /** Store a value at the tail. Refused when every slot is in use. */
    public boolean enqueue(int value) {
        if (count == capacity) {
            t.note("The buffer is full: enqueue refused");
            return false;
        }
        items.set(tail, value);
        items.mark(tail, "active");
        tail = (tail + 1) % capacity; // past the last slot comes slot 0
        items.pointer("tail", tail);
        count++;
        t.set("count", count);
        return true;
    }

    /** Take the oldest value from the head and return it, or null if the buffer is empty. */
    public Integer dequeue() {
        if (count == 0) {
            t.note("The buffer is empty: dequeue refused");
            return null;
        }
        int value = items.get(head);
        items.mark(head, "idle");
        head = (head + 1) % capacity;
        items.pointer("head", head);
        count--;
        t.set("count", count);
        return value;
    }

    /** The values from oldest to newest, untraced. */
    public List<Integer> toList() {
        int[] slots = items.toArray();
        List<Integer> values = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            values.add(slots[(head + k) % capacity]);
        }
        return values;
    }

    private static void apply(CircularBuffer buffer, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "enqueue" -> buffer.enqueue(operation.get(1).asInt());
            case "dequeue" -> buffer.dequeue();
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        CircularBuffer buffer = new CircularBuffer(t, input.get("capacity").asInt());
        for (Json operation : input.get("operations").asList()) {
            apply(buffer, operation);
        }
    }
}
