package algoviz;

import java.util.ArrayList;
import java.util.List;

/**
 * A priority queue of short strings. Ties go to the string that comes first by character code,
 * then to the earlier push, in every language.
 */
public final class TracedSymbolPriorityQueue {
    private final Tracer t;
    private final String id;
    private final List<String> values = new ArrayList<>();
    private final List<Double> priorities = new ArrayList<>();

    TracedSymbolPriorityQueue(Tracer t, String id) {
        this.t = t;
        this.id = id;
        t.emit("seq.new", "id", id, "kind", "priority", "of", null);
    }

    public int size() {
        return values.size();
    }

    public boolean isEmpty() {
        return values.isEmpty();
    }

    public double minPriority() {
        return priorities.get(0);
    }

    public void push(String value, double priority) {
        int i = 0;
        while (i < values.size()
                && (priorities.get(i) < priority
                        || (priorities.get(i) == priority && values.get(i).compareTo(value) <= 0))) {
            i++;
        }
        values.add(i, value);
        priorities.add(i, priority);
        t.emit("seq.insert", "id", id, "i", i, "value", value, "priority", priority);
    }

    public String pop() {
        priorities.remove(0);
        String value = values.remove(0);
        t.emit("seq.pop_front", "id", id);
        return value;
    }
}
