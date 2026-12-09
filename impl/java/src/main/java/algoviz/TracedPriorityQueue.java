package algoviz;

import java.util.ArrayList;
import java.util.List;

/**
 * A queue that always pops the value with the smallest priority. Ties go to the smaller
 * value, then to the earlier push, in every language.
 */
public final class TracedPriorityQueue {
    private final Tracer t;
    private final String id;
    private final List<Integer> values = new ArrayList<>();
    private final List<Double> priorities = new ArrayList<>();

    TracedPriorityQueue(Tracer t, String id, String of) {
        this.t = t;
        this.id = id;
        t.emit("seq.new", "id", id, "kind", "priority", "of", of);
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

    public void push(int value, double priority) {
        int i = 0;
        while (i < values.size()
                && (priorities.get(i) < priority || (priorities.get(i) == priority && values.get(i) <= value))) {
            i++;
        }
        values.add(i, value);
        priorities.add(i, priority);
        t.emit("seq.insert", "id", id, "i", i, "value", value, "priority", priority);
    }

    public int pop() {
        priorities.remove(0);
        int value = values.remove(0);
        t.emit("seq.pop_front", "id", id);
        return value;
    }
}
