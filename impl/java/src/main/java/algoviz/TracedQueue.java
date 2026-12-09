package algoviz;

import java.util.ArrayDeque;

/** A first-in, first-out queue of integers. */
public final class TracedQueue {
    private final Tracer t;
    private final String id;
    private final ArrayDeque<Integer> items = new ArrayDeque<>();

    TracedQueue(Tracer t, String id, String of) {
        this.t = t;
        this.id = id;
        t.emit("seq.new", "id", id, "kind", "queue", "of", of);
    }

    public int size() {
        return items.size();
    }

    public boolean isEmpty() {
        return items.isEmpty();
    }

    public int front() {
        return items.peekFirst();
    }

    public void push(int value) {
        items.addLast(value);
        t.emit("seq.push_back", "id", id, "value", value);
    }

    public int pop() {
        int value = items.removeFirst();
        t.emit("seq.pop_front", "id", id);
        return value;
    }
}
