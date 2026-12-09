package algoviz;

/** A string of printable ASCII characters, drawn as a row of tiles. */
public final class TracedText {
    private final Tracer t;
    private final String id;
    private String s;

    TracedText(Tracer t, String id, String text) {
        this.t = t;
        this.id = id;
        this.s = text;
        t.emit("text.new", "id", id, "text", text);
    }

    public int size() {
        return s.length();
    }

    /** Character i, recorded as a read. */
    public char get(int i) {
        t.emit("text.get", "id", id, "i", i);
        return s.charAt(i);
    }

    /** Character i, untraced. */
    public char peek(int i) {
        return s.charAt(i);
    }

    /** The whole string, untraced. */
    @Override
    public String toString() {
        return s;
    }

    /** Is character i the same as character j of the other text? The other text may be this one. */
    public boolean equal(int i, TracedText other, int j) {
        t.emit("text.compare", "id", id, "i", i, "other", other.id, "j", j);
        return s.charAt(i) == other.s.charAt(j);
    }

    /** Draw this text under another, with its first character below position offset. */
    public void align(TracedText under, int offset) {
        t.emit("text.align", "id", id, "under", under.id, "offset", offset);
    }

    /** Add characters at the end. */
    public void append(String text) {
        s += text;
        t.emit("text.append", "id", id, "text", text);
    }

    /** Remove {@code count} characters starting at {@code i} and put {@code text} in their place. */
    public void splice(int i, int count, String text) {
        s = s.substring(0, i) + text + s.substring(i + count);
        t.emit("text.splice", "id", id, "i", i, "count", count, "text", text);
    }

    /** Replace character {@code i}. */
    public void set(int i, char c) {
        splice(i, 1, String.valueOf(c));
    }

    /** Insert characters before position {@code i}. */
    public void insert(int i, String text) {
        splice(i, 0, text);
    }

    /** Remove one character at {@code i}. */
    public void remove(int i) {
        splice(i, 1, "");
    }

    /** Remove {@code count} characters starting at {@code i}. */
    public void remove(int i, int count) {
        splice(i, count, "");
    }

    /** Remove every character. */
    public void clear() {
        splice(0, s.length(), "");
    }

    public void mark(int i, String state) {
        t.emit("text.mark", "id", id, "i", i, "state", state);
    }

    /** Highlight the inclusive range lo..hi. lo > hi removes it. */
    public void range(String name, int lo, int hi) {
        t.emit("text.range", "id", id, "name", name, "lo", lo, "hi", hi);
    }

    /** Show a named index pointer. -1 removes it. */
    public void pointer(String name, int i) {
        t.emit("text.pointer", "id", id, "name", name, "i", i);
    }
}
