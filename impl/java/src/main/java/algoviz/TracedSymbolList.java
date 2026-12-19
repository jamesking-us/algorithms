package algoviz;

import java.util.ArrayList;
import java.util.List;

/** A growing list of short strings. */
public final class TracedSymbolList {
    private final Tracer t;
    private final String id;
    private final List<String> items = new ArrayList<>();

    TracedSymbolList(Tracer t, String id) {
        this.t = t;
        this.id = id;
        t.emit("seq.new", "id", id, "kind", "list", "of", null);
    }

    public int size() {
        return items.size();
    }

    public boolean isEmpty() {
        return items.isEmpty();
    }

    public String get(int i) {
        return items.get(i);
    }

    /** The current contents, untraced. */
    public List<String> toList() {
        return List.copyOf(items);
    }

    public void append(String value) {
        items.add(value);
        t.emit("seq.push_back", "id", id, "value", value);
    }
}
