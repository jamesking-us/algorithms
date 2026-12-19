package algoviz;

/** A fixed-length array of integers. */
public final class TracedArray {
    private final Tracer t;
    private final String id;
    private final int[] a;

    TracedArray(Tracer t, String id, int[] values, String layout) {
        this.t = t;
        this.id = id;
        this.a = values;
        if (layout.equals("bars")) t.emit("array.new", "id", id, "values", values.clone());
        else t.emit("array.new", "id", id, "values", values.clone(), "layout", layout);
    }

    TracedArray(Tracer t, String id, int[] values, java.util.List<String> labels) {
        if (labels.size() != values.length) {
            throw new IllegalArgumentException("an array needs exactly one label per element");
        }
        this.t = t;
        this.id = id;
        this.a = values;
        t.emit("array.new", "id", id, "values", values.clone(), "labels", java.util.List.copyOf(labels));
    }

    public int size() {
        return a.length;
    }

    public int get(int i) {
        t.emit("array.get", "id", id, "i", i);
        return a[i];
    }

    public void set(int i, int value) {
        a[i] = value;
        t.emit("array.set", "id", id, "i", i, "value", value);
    }

    /** Is a[i] &lt; a[j]? */
    public boolean less(int i, int j) {
        t.emit("array.compare", "id", id, "i", i, "j", j);
        return a[i] < a[j];
    }

    public void swap(int i, int j) {
        int held = a[i];
        a[i] = a[j];
        a[j] = held;
        t.emit("array.swap", "id", id, "i", i, "j", j);
    }

    public void mark(int i, String state) {
        t.emit("array.mark", "id", id, "i", i, "state", state);
    }

    /** Highlight the inclusive range lo..hi. lo &gt; hi removes it. */
    public void range(String name, int lo, int hi) {
        t.emit("array.range", "id", id, "name", name, "lo", lo, "hi", hi);
    }

    /** Show a named index pointer. -1 removes it. */
    public void pointer(String name, int i) {
        t.emit("array.pointer", "id", id, "name", name, "i", i);
    }

    /** Say how much of the array is in use: slots from size on are empty, and slots from capacity on do not exist. */
    public void extent(int size, int capacity) {
        t.emit("array.extent", "id", id, "size", size, "capacity", capacity);
    }

    /** Element i, untraced. */
    public int peek(int i) {
        return a[i];
    }

    /** The current contents, untraced. */
    public int[] toArray() {
        return a.clone();
    }
}
