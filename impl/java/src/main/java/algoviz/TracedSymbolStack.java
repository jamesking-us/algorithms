package algoviz;

import java.util.ArrayDeque;

/** A last-in, first-out stack of short strings, such as operators or brackets. */
public final class TracedSymbolStack {
    private final Tracer t;
    private final String id;
    private final ArrayDeque<String> items = new ArrayDeque<>();

    TracedSymbolStack(Tracer t, String id) {
        this.t = t;
        this.id = id;
        t.emit("seq.new", "id", id, "kind", "stack", "of", null);
    }

    public int size() {
        return items.size();
    }

    public boolean isEmpty() {
        return items.isEmpty();
    }

    public String top() {
        return items.peekLast();
    }

    public void push(String value) {
        items.addLast(value);
        t.emit("seq.push_back", "id", id, "value", value);
    }

    public String pop() {
        String value = items.removeLast();
        t.emit("seq.pop_back", "id", id);
        return value;
    }
}
