// A doubly linked list: nodes that each hold a value and links to both neighbours.
package topics.linear;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class DoublyLinkedList {
    private final Tracer t;
    private final TracedNodes nodes;
    private TracedNode head;
    private TracedNode tail;

    public DoublyLinkedList(Tracer t) {
        this.t = t;
        nodes = t.nodes("list", "list");
    }

    /** Add a value at the head. Constant time. */
    public void pushFront(int value) {
        TracedNode node = nodes.create(value);
        if (head == null) {
            tail = node;
            nodes.pointer("tail", tail);
        } else {
            node.setNext(head); // the new node's own link first
            head.setPrev(node);
        }
        head = node;
        nodes.pointer("head", head);
    }

    /** Add a value at the tail. Constant time. */
    public void pushBack(int value) {
        TracedNode node = nodes.create(value);
        if (tail == null) {
            head = node;
            nodes.pointer("head", head);
        } else {
            node.setPrev(tail); // the new node's own link first
            tail.setNext(node);
        }
        tail = node;
        nodes.pointer("tail", tail);
    }

    /** Remove the head and return its value, or null if the list is empty. Constant time. */
    public Integer popFront() {
        TracedNode node = head;
        if (node == null) {
            t.note("The list is empty: nothing to pop");
            return null;
        }
        int value = node.value();
        unlink(node);
        return value;
    }

    /** Remove the tail and return its value, or null if the list is empty. Constant time. */
    public Integer popBack() {
        TracedNode node = tail;
        if (node == null) {
            t.note("The list is empty: nothing to pop");
            return null;
        }
        int value = node.value();
        unlink(node);
        return value;
    }

    /** Walk from the head to the first node holding the value. Leaves {@code cur} showing. */
    public TracedNode find(int value) {
        TracedNode cur = head;
        nodes.pointer("cur", cur);
        while (cur != null && cur.value() != value) {
            cur = cur.next();
            nodes.pointer("cur", cur);
        }
        return cur;
    }

    /** Insert a value just after the first node holding {@code target}. */
    public boolean insertAfter(int target, int value) {
        TracedNode node = find(target);
        if (node != null) {
            TracedNode fresh = nodes.create(value);
            TracedNode after = node.next();
            fresh.setPrev(node); // the new node's two links first:
            fresh.setNext(after); // so far nothing in the list has changed
            node.setNext(fresh);
            if (after == null) {
                tail = fresh;
                nodes.pointer("tail", tail);
            } else {
                after.setPrev(fresh);
            }
        }
        nodes.drop("cur");
        return node != null;
    }

    /** Unlink and release the first node holding the value. */
    public boolean remove(int value) {
        TracedNode node = find(value);
        if (node != null) {
            unlink(node);
        }
        nodes.drop("cur");
        return node != null;
    }

    /** Take a node out of the list. It knows both neighbours, so nothing is searched for. */
    public void unlink(TracedNode node) {
        TracedNode before = node.prev();
        TracedNode after = node.next();
        if (before == null) {
            head = after;
            nodes.pointer("head", head);
        } else {
            before.setNext(after);
        }
        if (after == null) {
            tail = before;
            nodes.pointer("tail", tail);
        } else {
            after.setPrev(before);
        }
        nodes.free(node);
    }

    /** The values from head to tail, untraced. */
    public List<Integer> toList() {
        List<Integer> values = new ArrayList<>();
        for (TracedNode node = head; node != null; node = node.next()) {
            values.add(node.peek());
        }
        return values;
    }

    private static void apply(DoublyLinkedList items, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "push_front" -> items.pushFront(operation.get(1).asInt());
            case "push_back" -> items.pushBack(operation.get(1).asInt());
            case "pop_front" -> items.popFront();
            case "pop_back" -> items.popBack();
            case "insert_after" -> items.insertAfter(operation.get(1).asInt(), operation.get(2).asInt());
            case "remove" -> items.remove(operation.get(1).asInt());
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        DoublyLinkedList items = new DoublyLinkedList(t);
        for (Json operation : input.get("operations").asList()) {
            apply(items, operation);
        }
    }
}
