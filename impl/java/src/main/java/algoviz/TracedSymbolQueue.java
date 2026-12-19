package algoviz;

import java.util.ArrayDeque;

/** A first-in, first-out queue of short strings, such as process names. */
public final class TracedSymbolQueue {
    private final Tracer t;
    private final String id;
    private final ArrayDeque<String> items = new ArrayDeque<>();

    TracedSymbolQueue(Tracer t, String id) {
        this.t = t;
        this.id = id;
        t.emit("seq.new", "id", id, "kind", "queue", "of", null);
    }

    public int size() {
        return items.size();
    }

    public boolean isEmpty() {
        return items.isEmpty();
    }

    public String front() {
        return items.peekFirst();
    }

    public void push(String value) {
        items.addLast(value);
        t.emit("seq.push_back", "id", id, "value", value);
    }

    public String pop() {
        String value = items.removeFirst();
        t.emit("seq.pop_front", "id", id);
        return value;
    }
}
