// A deque (double-ended queue): values go in and out at both ends of a circular array.
package topics.linear;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Deque {
    private final Tracer t;
    private final int capacity;
    private final TracedArray items;
    private int front = 0; // index of the first value
    private int back = 0; // index of the slot just past the last value
    private int count = 0;

    public Deque(Tracer t, int capacity) {
        this.t = t;
        this.capacity = capacity;
        items = t.array("items", new int[capacity]);
        items.pointer("front", front);
        items.pointer("back", back);
        t.set("count", count);
    }

    /** Add a value at the back. Refused when every slot is in use. */
    public boolean pushBack(int value) {
        if (count == capacity) {
            t.note("The deque is full: push refused");
            return false;
        }
        items.set(back, value);
        items.mark(back, "active");
        back = (back + 1) % capacity;
        items.pointer("back", back);
        count++;
        t.set("count", count);
        return true;
    }

    /** Add a value at the front. Refused when every slot is in use. */
    public boolean pushFront(int value) {
        if (count == capacity) {
            t.note("The deque is full: push refused");
            return false;
        }
        front = (front - 1 + capacity) % capacity; // before slot 0 comes the last slot
        items.pointer("front", front);
        items.set(front, value);
        items.mark(front, "active");
        count++;
        t.set("count", count);
        return true;
    }

    /** Remove the first value and return it, or null if the deque is empty. */
    public Integer popFront() {
        if (count == 0) {
            t.note("The deque is empty: pop refused");
            return null;
        }
        int value = items.get(front);
        items.mark(front, "idle");
        front = (front + 1) % capacity;
        items.pointer("front", front);
        count--;
        t.set("count", count);
        return value;
    }

    /** Remove the last value and return it, or null if the deque is empty. */
    public Integer popBack() {
        if (count == 0) {
            t.note("The deque is empty: pop refused");
            return null;
        }
        back = (back - 1 + capacity) % capacity;
        items.pointer("back", back);
        int value = items.get(back);
        items.mark(back, "idle");
        count--;
        t.set("count", count);
        return value;
    }

    /** The values from front to back, untraced. */
    public List<Integer> toList() {
        int[] slots = items.toArray();
        List<Integer> values = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            values.add(slots[(front + k) % capacity]);
        }
        return values;
    }

    private static void apply(Deque deque, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "push_front" -> deque.pushFront(operation.get(1).asInt());
            case "push_back" -> deque.pushBack(operation.get(1).asInt());
            case "pop_front" -> deque.popFront();
            case "pop_back" -> deque.popBack();
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        Deque deque = new Deque(t, input.get("capacity").asInt());
        for (Json operation : input.get("operations").asList()) {
            apply(deque, operation);
        }
    }
}
