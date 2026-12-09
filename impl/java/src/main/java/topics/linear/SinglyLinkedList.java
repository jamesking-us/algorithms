// A singly linked list: nodes that each hold a value and a link to the next node.
package topics.linear;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SinglyLinkedList {
    private final TracedNodes nodes;
    private TracedNode head;
    private TracedNode tail;

    public SinglyLinkedList(Tracer t) {
        nodes = t.nodes("list", "list");
    }

    /** Add a value at the head. Constant time. */
    public void pushFront(int value) {
        TracedNode node = nodes.create(value);
        node.setNext(head);
        head = node;
        nodes.pointer("head", head);
        if (tail == null) {
            tail = node;
            nodes.pointer("tail", tail);
        }
    }

    /** Add a value at the tail. Constant time, because the list remembers its tail. */
    public void pushBack(int value) {
        TracedNode node = nodes.create(value);
        if (tail == null) {
            head = node;
            nodes.pointer("head", head);
        } else {
            tail.setNext(node);
        }
        tail = node;
        nodes.pointer("tail", tail);
    }

    /** Return the first node holding the value, or null. Walks from the head. */
    public TracedNode find(int value) {
        TracedNode cur = head;
        nodes.pointer("cur", cur);
        while (cur != null && cur.value() != value) {
            cur = cur.next();
            nodes.pointer("cur", cur);
        }
        nodes.drop("cur");
        return cur;
    }

    /** Insert a value just after the first node holding {@code target}. */
    public boolean insertAfter(int target, int value) {
        TracedNode node = find(target);
        if (node == null) {
            return false;
        }
        TracedNode fresh = nodes.create(value);
        fresh.setNext(node.next()); // first, so the rest of the list is never lost
        node.setNext(fresh);
        if (tail == node) {
            tail = fresh;
            nodes.pointer("tail", tail);
        }
        return true;
    }

    /** Unlink and release the first node holding the value. */
    public boolean remove(int value) {
        TracedNode prev = null;
        TracedNode cur = head;
        nodes.pointer("cur", cur);
        while (cur != null && cur.value() != value) {
            prev = cur;
            cur = cur.next();
            nodes.pointer("prev", prev);
            nodes.pointer("cur", cur);
        }
        if (cur != null) {
            if (prev == null) {
                head = cur.next();
                nodes.pointer("head", head);
            } else {
                prev.setNext(cur.next());
            }
            if (tail == cur) {
                tail = prev;
                nodes.pointer("tail", tail);
            }
            nodes.free(cur);
        }
        nodes.drop("prev");
        nodes.drop("cur");
        return cur != null;
    }

    /** Reverse the list in place by turning every link around. */
    public void reverse() {
        TracedNode prev = null;
        TracedNode cur = head;
        tail = head;
        nodes.pointer("tail", tail);
        while (cur != null) {
            nodes.pointer("prev", prev);
            nodes.pointer("cur", cur);
            TracedNode following = cur.next();
            cur.setNext(prev);
            prev = cur;
            cur = following;
        }
        head = prev;
        nodes.pointer("head", head);
        nodes.drop("prev");
        nodes.drop("cur");
    }

    /** The values from head to tail, untraced. */
    public List<Integer> toList() {
        List<Integer> values = new ArrayList<>();
        for (TracedNode node = head; node != null; node = node.next()) {
            values.add(node.peek());
        }
        return values;
    }

    private static void apply(SinglyLinkedList items, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "push_front" -> items.pushFront(operation.get(1).asInt());
            case "push_back" -> items.pushBack(operation.get(1).asInt());
            case "find" -> items.find(operation.get(1).asInt());
            case "insert_after" -> items.insertAfter(operation.get(1).asInt(), operation.get(2).asInt());
            case "remove" -> items.remove(operation.get(1).asInt());
            case "reverse" -> items.reverse();
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        SinglyLinkedList items = new SinglyLinkedList(t);
        for (Json operation : input.get("operations").asList()) {
            apply(items, operation);
        }
    }
}
