// A persistent linked list: an update never changes a node. It copies the nodes from the head
// down to the change and shares everything after it, so every earlier version stays intact.
package topics.linear;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Every version of a list of integers. A version is nothing but the node it starts at.
 *
 * <p>Nodes are never changed once they are linked into a version. Setting, inserting or removing
 * at position i copies the i nodes before it and links the last copy to nodes that are
 * already there, which the new version then shares with the old one.
 */
public final class PersistentList {
    private static final String REST = "rest"; // the link from a node to the rest of its list

    private final Tracer t;
    private final TracedNodes nodes;
    private final List<TracedNode> heads = new ArrayList<>();
    private final List<TracedNode> marked = new ArrayList<>(); // nodes the last operation marked

    /** The first and last copies made, and the old node at the position where copying stopped. */
    private record Prefix(TracedNode first, TracedNode last, TracedNode old) {}

    public PersistentList(Tracer t, List<Integer> values) {
        this.t = t;
        this.nodes = t.nodes("versions", "tree");
        t.legend("frontier", "New copy");
        t.legend("tree", "Shared");
        TracedNode head = null;
        for (int k = values.size() - 1; k >= 0; k--) { // build from the back, each node in front of the last
            TracedNode node = nodes.create(values.get(k));
            if (head != null) {
                node.setChild(REST, head);
            }
            head = node;
        }
        addVersion(head);
    }

    /** How many nodes come before position {@code index}, and so must be copied. */
    static String copying(int index) {
        if (index == 0) {
            return "no node before it, so nothing to copy";
        }
        if (index == 1) {
            return "copy the node before it";
        }
        return "copy the " + index + " nodes before it";
    }

    /** The number of versions. */
    public int count() {
        return heads.size();
    }

    /** The number of nodes in a version, untraced. */
    public int length(int version) {
        int length = 0;
        for (TracedNode node = heads.get(version); node != null; node = node.child(REST)) {
            length++;
        }
        return length;
    }

    /** Copy the first {@code index} nodes of a version, linked in the same order. */
    private Prefix copyPrefix(int version, int index) {
        clearMarks();
        TracedNode first = null;
        TracedNode last = null;
        TracedNode old = heads.get(version);
        nodes.pointer("old", old);
        for (int k = 0; k < index; k++) {
            int value = old.value();
            TracedNode copy = nodes.create(value);
            mark(copy, "frontier");
            if (last == null) {
                first = copy;
            } else {
                last.setChild(REST, copy);
            }
            last = copy;
            old = old.child(REST);
            nodes.pointer("old", old);
        }
        return new Prefix(first, last, old);
    }

    /** Link the copied nodes to {@code rest}, which the new version shares. Returns its first node. */
    private TracedNode join(TracedNode first, TracedNode last, TracedNode rest) {
        nodes.drop("old");
        if (rest != null) {
            mark(rest, "tree");
        }
        if (last == null) {
            return rest;
        }
        if (rest != null) {
            last.setChild(REST, rest);
        }
        return first;
    }

    /** A new version with position {@code index} holding {@code value}. Returns its number, or -1. */
    public int set(int version, int index, int value) {
        if (index >= length(version)) {
            t.note("v" + version + " has no position " + index);
            return -1;
        }
        t.note("Set position " + index + " of v" + version + " to " + value + ": " + copying(index));
        Prefix prefix = copyPrefix(version, index);
        TracedNode first = prefix.first();
        TracedNode fresh = nodes.create(value);
        mark(fresh, "frontier");
        if (prefix.last() == null) {
            first = fresh;
        } else {
            prefix.last().setChild(REST, fresh);
        }
        return addVersion(join(first, fresh, prefix.old().child(REST)));
    }

    /** A new version with {@code value} inserted before position {@code index}. Returns its number, or -1. */
    public int insert(int version, int index, int value) {
        if (index > length(version)) {
            t.note("v" + version + " has no position " + index);
            return -1;
        }
        t.note("Insert " + value + " at position " + index + " of v" + version + ": " + copying(index));
        Prefix prefix = copyPrefix(version, index);
        TracedNode first = prefix.first();
        TracedNode fresh = nodes.create(value);
        mark(fresh, "frontier");
        if (prefix.last() == null) {
            first = fresh;
        } else {
            prefix.last().setChild(REST, fresh);
        }
        return addVersion(join(first, fresh, prefix.old()));
    }

    /** A new version without position {@code index}. Returns its number, or -1. */
    public int remove(int version, int index) {
        if (index >= length(version)) {
            t.note("v" + version + " has no position " + index);
            return -1;
        }
        t.note("Remove position " + index + " of v" + version + ": " + copying(index));
        Prefix prefix = copyPrefix(version, index);
        return addVersion(join(prefix.first(), prefix.last(), prefix.old().child(REST)));
    }

    /** The value at position {@code index} of a version: a walk from that version's first node. */
    public Integer get(int version, int index) {
        clearMarks();
        TracedNode node = heads.get(version);
        nodes.pointer("cur", node);
        for (int k = 0; k < index; k++) {
            if (node == null) {
                break;
            }
            node = node.child(REST);
            nodes.pointer("cur", node);
        }
        if (node == null) {
            nodes.drop("cur");
            t.note("v" + version + " has no position " + index);
            return null;
        }
        int value = node.value();
        mark(node, "path");
        nodes.drop("cur");
        t.note("Position " + index + " of v" + version + " holds " + value);
        return value;
    }

    /** A version's values from the front, untraced. */
    public List<Integer> values(int version) {
        List<Integer> found = new ArrayList<>();
        for (TracedNode node = heads.get(version); node != null; node = node.child(REST)) {
            found.add(node.peek());
        }
        return found;
    }

    private int addVersion(TracedNode head) {
        int number = heads.size();
        heads.add(head);
        if (head != null) {
            // Name the versions that start at this node beside it.
            StringBuilder names = new StringBuilder();
            for (int v = 0; v < heads.size(); v++) {
                TracedNode other = heads.get(v);
                if (other != null && other.id() == head.id()) {
                    names.append(names.length() > 0 ? " v" : "v").append(v);
                }
            }
            head.note(names.toString());
        }
        StringBuilder shown = new StringBuilder();
        for (int value : values(number)) {
            shown.append(shown.length() > 0 ? " " : "").append(value);
        }
        t.set("v" + number, shown.length() > 0 ? shown.toString() : "empty");
        return number;
    }

    private void mark(TracedNode node, String state) {
        node.mark(state);
        marked.add(node);
    }

    private void clearMarks() {
        for (TracedNode node : marked) {
            node.mark("idle");
        }
        marked.clear();
    }

    public static void run(Json input, Tracer t) {
        List<Integer> values = new ArrayList<>();
        for (Json value : input.get("values").asList()) {
            values.add(value.asInt());
        }
        PersistentList lists = new PersistentList(t, values);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int version = operation.get(1).asInt();
            if (version >= lists.count()) {
                t.note("There is no v" + version);
                continue;
            }
            switch (name) {
                case "set" -> lists.set(version, operation.get(2).asInt(), operation.get(3).asInt());
                case "insert" -> lists.insert(version, operation.get(2).asInt(), operation.get(3).asInt());
                case "remove" -> lists.remove(version, operation.get(2).asInt());
                case "push_front" -> lists.insert(version, 0, operation.get(2).asInt());
                case "pop_front" -> lists.remove(version, 0);
                case "get" -> lists.get(version, operation.get(2).asInt());
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
