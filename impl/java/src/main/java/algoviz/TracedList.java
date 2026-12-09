package algoviz;

import java.util.ArrayList;
import java.util.List;

/** A growing list of integers, for showing output such as a visiting order. */
public final class TracedList {
    private final Tracer t;
    private final String id;
    private final List<Integer> items = new ArrayList<>();

    TracedList(Tracer t, String id, String of) {
        this.t = t;
        this.id = id;
        t.emit("seq.new", "id", id, "kind", "list", "of", of);
    }

    public int size() {
        return items.size();
    }

    public boolean isEmpty() {
        return items.isEmpty();
    }

    public int get(int i) {
        return items.get(i);
    }

    public int[] toArray() {
        return items.stream().mapToInt(Integer::intValue).toArray();
    }

    public void append(int value) {
        items.add(value);
        t.emit("seq.push_back", "id", id, "value", value);
    }
}
