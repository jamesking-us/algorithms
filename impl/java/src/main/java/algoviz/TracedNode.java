package algoviz;

import java.util.HashMap;
import java.util.Map;

/** One node of a linked structure. Create nodes with {@link TracedNodes#create(int)}. */
public final class TracedNode {
    private final Tracer t;
    private final String pool;
    private final int id;
    private final Map<String, TracedNode> links = new HashMap<>();
    private int value;

    TracedNode(Tracer t, String pool, int id, int value) {
        this.t = t;
        this.pool = pool;
        this.id = id;
        this.value = value;
    }

    /** The node's number, in order of creation. */
    public int id() {
        return id;
    }

    public int value() {
        t.emit("nodes.read", "id", pool, "node", id);
        return value;
    }

    public void setValue(int value) {
        this.value = value;
        t.emit("nodes.value", "id", pool, "node", id, "value", value);
    }

    /** The node's value, untraced. */
    public int peek() {
        return value;
    }

    /** The node that link {@code field} points to, or null. */
    public TracedNode child(String field) {
        return links.get(field);
    }

    public void setChild(String field, TracedNode node) {
        links.put(field, node);
        t.emit("nodes.link", "id", pool, "node", id, "field", field, "to", node == null ? null : node.id);
    }

    public TracedNode next() {
        return child("next");
    }

    public TracedNode prev() {
        return child("prev");
    }

    public TracedNode left() {
        return child("left");
    }

    public TracedNode right() {
        return child("right");
    }

    public TracedNode parent() {
        return child("parent");
    }

    public void setNext(TracedNode node) {
        setChild("next", node);
    }

    public void setPrev(TracedNode node) {
        setChild("prev", node);
    }

    public void setLeft(TracedNode node) {
        setChild("left", node);
    }

    public void setRight(TracedNode node) {
        setChild("right", node);
    }

    public void setParent(TracedNode node) {
        setChild("parent", node);
    }

    public void mark(String state) {
        t.emit("nodes.mark", "id", pool, "node", id, "state", state);
    }

    /** Show a few characters beside the node: a height, a bound, a count. An empty string removes them. */
    public void note(String text) {
        t.emit("nodes.note", "id", pool, "node", id, "text", text);
    }

    /** Paint the node "red" or "black", as a red-black tree does. An empty string removes the paint. */
    public void colour(String colour) {
        t.emit("nodes.colour", "id", pool, "node", id, "colour", colour);
    }
}
