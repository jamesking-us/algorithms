package algoviz;

import java.util.List;

/** A pool of separately allocated nodes joined by links: a linked list or a tree. */
public final class TracedNodes {
    private final Tracer t;
    private final String id;
    private int count;

    TracedNodes(Tracer t, String id, String layout) {
        this.t = t;
        this.id = id;
        t.emit("nodes.new", "id", id, "layout", layout);
    }

    /** Allocate a node. */
    public TracedNode create(int value) {
        return create(value, null);
    }

    /** Allocate a node that shows {@code label} instead of its value. */
    public TracedNode create(int value, String label) {
        TracedNode node = new TracedNode(t, id, count++, value);
        t.emit("nodes.add", "id", id, "node", node.id(), "value", value, "label", label);
        return node;
    }

    /** Allocate a node that holds several keys in order, as a B-tree node does. */
    public TracedNode createKeys(List<Integer> keys) {
        TracedNode node = new TracedNode(t, id, count++, 0);
        node.initKeys(keys);
        t.emit("nodes.add", "id", id, "node", node.id(), "keys", TracedNode.ints(keys));
        return node;
    }

    /** Release a node that nothing links to any more. */
    public void free(TracedNode node) {
        t.emit("nodes.free", "id", id, "node", node.id());
    }

    /** Show a named reference to a node. Null shows it pointing at nothing. */
    public void pointer(String name, TracedNode node) {
        t.emit("nodes.pointer", "id", id, "name", name, "node", node == null ? null : node.id());
    }

    /** Stop showing a named reference. */
    public void drop(String name) {
        t.emit("nodes.drop", "id", id, "name", name);
    }
}
