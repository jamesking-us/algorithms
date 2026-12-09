// A queue: first in, first out. Built on singly linked nodes, it never fills up.
package topics.linear;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Queue {
    private final Tracer t;
    private final TracedNodes nodes;
    private TracedNode front; // the oldest value: the next to leave
    private TracedNode back; // the newest value

    public Queue(Tracer t) {
        this.t = t;
        nodes = t.nodes("list", "list");
    }

    /** Add a value at the back. Constant time. */
    public void enqueue(int value) {
        TracedNode node = nodes.create(value);
        if (back == null) {
            front = node;
            nodes.pointer("front", front);
        } else {
            back.setNext(node);
        }
        back = node;
        nodes.pointer("back", back);
    }

    /** Remove the value at the front and return it, or null if the queue is empty. */
    public Integer dequeue() {
        TracedNode node = front;
        if (node == null) {
            t.note("The queue is empty: dequeue refused");
            return null;
        }
        int value = node.value();
        front = node.next();
        nodes.pointer("front", front);
        if (front == null) {
            back = null;
            nodes.pointer("back", back);
        }
        nodes.free(node);
        return value;
    }

    /** Return the value at the front without removing it, or null if the queue is empty. */
    public Integer peek() {
        if (front == null) {
            t.note("The queue is empty: nothing to peek at");
            return null;
        }
        return front.value();
    }

    /** The values from front to back, untraced. */
    public List<Integer> toList() {
        List<Integer> values = new ArrayList<>();
        for (TracedNode node = front; node != null; node = node.next()) {
            values.add(node.peek());
        }
        return values;
    }

    private static void apply(Queue queue, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "enqueue" -> queue.enqueue(operation.get(1).asInt());
            case "dequeue" -> queue.dequeue();
            case "peek" -> queue.peek();
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        Queue queue = new Queue(t);
        for (Json operation : input.get("operations").asList()) {
            apply(queue, operation);
        }
    }
}
