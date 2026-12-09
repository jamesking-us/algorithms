package algoviz;

import java.util.ArrayDeque;

/** A last-in, first-out stack of integers. */
public final class TracedStack {
    private final Tracer t;
    private final String id;
    private final ArrayDeque<Integer> items = new ArrayDeque<>();

    TracedStack(Tracer t, String id, String of) {
        this.t = t;
        this.id = id;
        t.emit("seq.new", "id", id, "kind", "stack", "of", of);
    }

    public int size() {
        return items.size();
    }

    public boolean isEmpty() {
        return items.isEmpty();
    }

    public int top() {
        return items.peekLast();
    }

    public void push(int value) {
        items.addLast(value);
        t.emit("seq.push_back", "id", id, "value", value);
    }

    public int pop() {
        int value = items.removeLast();
        t.emit("seq.pop_back", "id", id);
        return value;
    }
}
