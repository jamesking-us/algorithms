// Unrolled linked list: a linked list whose nodes each hold a small array of values. A full node
// splits in two when a value is inserted into it; a node less than half full after a deletion borrows
// from or merges with the next one.
package topics.linear;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

/**
 * Nodes in a chain, each holding between capacity / 2 and capacity values in order.
 *
 * <p>Only the last node may hold fewer. A node is drawn as its count, the number of values it holds,
 * with the values themselves in its note: the count is what a search reads to skip the node.
 */
public final class UnrolledLinkedList {
    private final Tracer t;
    private final int capacity;
    private final int half; // the fewest values a node other than the last should hold
    private final TracedNodes nodes;
    private final List<List<Integer>> values = new ArrayList<>(); // values.get(node.id()): the array the node holds
    private TracedNode head;
    private int size;

    /** Where a position is: the node that holds it, the node before that, and the position inside it. */
    private record Place(TracedNode before, TracedNode node, int index) {}

    public UnrolledLinkedList(Tracer t, int capacity) {
        this.t = t;
        this.capacity = capacity;
        this.half = capacity / 2;
        this.nodes = t.nodes("list", "list");
    }

    public int size() {
        return size;
    }

    /** A node's values as its note shows them. */
    private static String spell(List<Integer> values) {
        return values.stream().map(String::valueOf).collect(Collectors.joining(" "));
    }

    /** A new node holding {@code held}, not yet linked in. */
    private TracedNode create(List<Integer> held) {
        TracedNode node = nodes.create(held.size());
        values.add(new ArrayList<>(held));
        node.note(spell(held));
        return node;
    }

    /** Replace the values {@code node} holds, and its count. */
    private void store(TracedNode node, List<Integer> held) {
        values.set(node.id(), new ArrayList<>(held));
        node.setValue(held.size());
        node.note(spell(held));
    }

    /**
     * The node that holds position {@code index}, the node before it, and the position inside it.
     *
     * <p>Whole nodes are skipped by their counts: no value in them is read. An index equal to the
     * size finds the end of the last node.
     */
    private Place find(int index) {
        TracedNode before = null;
        TracedNode node = head;
        nodes.pointer("cur", node);
        int count = node.value();
        while (index > count || (index == count && node.next() != null)) {
            index -= count;
            before = node;
            node = node.next();
            nodes.pointer("cur", node);
            t.set("index", index);
            count = node.value();
        }
        return new Place(before, node, index);
    }

    /** Put {@code value} in at position {@code index}, splitting the node first if it is full. */
    public void insert(int index, int value) {
        t.set("index", index);
        if (head == null) {
            head = create(List.of(value));
            nodes.pointer("head", head);
            size++;
            return;
        }
        Place place = find(index);
        TracedNode node = place.node();
        int i = place.index();
        if (values.get(node.id()).size() == capacity) {
            // Full: the upper half of its values moves to a new node after it.
            List<Integer> full = values.get(node.id());
            TracedNode added = create(full.subList(half, full.size()));
            added.setNext(node.next());
            node.setNext(added);
            store(node, full.subList(0, half));
            if (i > half) {
                node = added;
                i -= half;
                nodes.pointer("cur", node);
            }
        }
        List<Integer> held = new ArrayList<>(values.get(node.id()));
        held.add(i, value);
        store(node, held);
        size++;
        nodes.drop("cur");
    }

    /**
     * Take out the value at position {@code index}. A node left less than half full borrows a value from
     * the next node, or, if that one has none to spare, takes all of its values and frees it.
     */
    public int remove(int index) {
        t.set("index", index);
        Place place = find(index);
        TracedNode node = place.node();
        List<Integer> held = new ArrayList<>(values.get(node.id()));
        int value = held.remove(place.index());
        store(node, held);
        size--;
        TracedNode following = node.next();
        if (held.size() < half && following != null) {
            List<Integer> more = values.get(following.id());
            if (more.size() > half) {
                // Borrow: the next node's first value moves to the end of this one.
                held.add(more.get(0));
                store(node, held);
                store(following, more.subList(1, more.size()));
            } else {
                // Merge: both fit in one node.
                held.addAll(more);
                store(node, held);
                node.setNext(following.next());
                nodes.free(following);
            }
        } else if (held.isEmpty()) {
            // The last node is empty: unlink it.
            if (place.before() == null) {
                head = null;
                nodes.pointer("head", null);
            } else {
                place.before().setNext(null);
            }
            nodes.free(node);
        }
        nodes.drop("cur");
        return value;
    }

    /** The value at position {@code index}: skip whole nodes, then look inside one. */
    public int get(int index) {
        t.set("index", index);
        Place place = find(index);
        int value = values.get(place.node().id()).get(place.index());
        nodes.drop("cur");
        return value;
    }

    public static void run(Json input, Tracer t) {
        UnrolledLinkedList items = new UnrolledLinkedList(t, input.get("capacity").asInt());
        t.set("size", 0);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            if (name.equals("append")) {
                items.insert(items.size(), operation.get(1).asInt());
            } else if (name.equals("insert")) {
                items.insert(Math.min(operation.get(1).asInt(), items.size()), operation.get(2).asInt());
            } else if (name.equals("remove")) {
                if (operation.get(1).asInt() < items.size()) {
                    items.remove(operation.get(1).asInt());
                }
            } else if (operation.get(1).asInt() < items.size()) {
                int position = operation.get(1).asInt();
                int value = items.get(position);
                t.note("Position " + position + " holds " + value);
            }
            t.set("size", items.size());
        }
    }
}
