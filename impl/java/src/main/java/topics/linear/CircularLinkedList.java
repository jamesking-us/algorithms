// A circular linked list: the last node links back to the first, so the list has no end.
package topics.linear;

import algoviz.Json;
import algoviz.TracedList;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** A ring of nodes known by its tail. The head is the node after the tail, one step away. */
public final class CircularLinkedList {
    private final TracedNodes nodes;
    private TracedNode tail;
    private int size;

    public CircularLinkedList(Tracer t) {
        nodes = t.nodes("ring", "list");
    }

    public TracedNodes nodes() {
        return nodes;
    }

    public TracedNode tail() {
        return tail;
    }

    public int size() {
        return size;
    }

    /** Add a value before the head: the new node goes in after the tail. */
    public void pushFront(int value) {
        TracedNode node = nodes.create(value);
        if (tail == null) {
            node.setNext(node);  // one node alone links to itself
            tail = node;
            nodes.pointer("tail", tail);
        } else {
            node.setNext(tail.next());
            tail.setNext(node);
        }
        size++;
    }

    /** Add a value after the tail: the same two links as pushFront, and then the tail moves on to it. */
    public void pushBack(int value) {
        pushFront(value);
        tail = tail.next();
        nodes.pointer("tail", tail);
    }

    /** Make the head the tail. Nothing is relinked: only the tail moves one step. */
    public void rotate() {
        if (tail != null) {
            tail = tail.next();
            nodes.pointer("tail", tail);
        }
    }

    /** Unlink the node after {@code prev} and return its value. */
    public int removeAfter(TracedNode prev) {
        TracedNode target = prev.next();
        int value = target.value();
        if (target == prev) {
            tail = null;
            nodes.pointer("tail", null);
        } else {
            prev.setNext(target.next());
            if (target == tail) {
                tail = prev;
                nodes.pointer("tail", tail);
            }
        }
        nodes.free(target);
        size--;
        return value;
    }

    /** Remove and return the head's value, or null if the ring is empty. */
    public Integer popFront() {
        if (tail == null) {
            return null;
        }
        return removeAfter(tail);
    }

    /** The values from head to tail, untraced. */
    public List<Integer> toList() {
        List<Integer> values = new ArrayList<>();
        if (tail != null) {
            TracedNode node = tail.next();
            while (true) {
                values.add(node.peek());
                if (node == tail) {
                    break;
                }
                node = node.next();
            }
        }
        return values;
    }

    /** Count round the ring and remove every {@code step}-th node until one is left. Returns the survivor's value. */
    public static Integer josephus(CircularLinkedList ring, int step, TracedList out) {
        if (ring.tail() == null) {
            return null;
        }
        TracedNode prev = ring.tail();
        while (ring.size() > 1) {
            for (int count = 0; count < step - 1; count++) {
                prev = prev.next();
                ring.nodes().pointer("prev", prev);
            }
            out.append(ring.removeAfter(prev));
        }
        ring.nodes().drop("prev");
        return ring.tail().value();
    }

    public static void run(Json input, Tracer t) {
        CircularLinkedList ring = new CircularLinkedList(t);
        for (Json value : input.get("values").asList()) {
            ring.pushBack(value.asInt());
        }
        TracedList out = null;
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            switch (name) {
                case "push_front" -> ring.pushFront(operation.get(1).asInt());
                case "push_back" -> ring.pushBack(operation.get(1).asInt());
                case "rotate" -> ring.rotate();
                case "pop_front" -> ring.popFront();
                case "josephus" -> {
                    if (out == null) {
                        out = t.list("removed");
                    }
                    Integer survivor = josephus(ring, operation.get(1).asInt(), out);
                    if (survivor != null) {
                        t.set("survivor", survivor);
                    }
                }
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
