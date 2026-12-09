// Floyd's cycle finding: a tortoise and a hare on a linked list that may loop back on itself.
package topics.searching;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class FloydCycleFinding {
    private FloydCycleFinding() {}

    /** The first node of a cycle and the cycle's length; start is null and length 0 if there is none. */
    public record Cycle(TracedNode start, int length) {}

    /** Return the first node of the cycle and the cycle's length, or (null, 0) if the list ends. */
    public static Cycle findCycle(TracedNodes nodes, Tracer t, TracedNode head) {
        // Phase 1: the hare takes two steps for every one the tortoise takes.
        TracedNode tortoise = head;
        TracedNode hare = head;
        nodes.pointer("tortoise", tortoise);
        nodes.pointer("hare", hare);
        int steps = 0;
        boolean met = false;
        while (hare != null && hare.next() != null) {
            tortoise = tortoise.next();
            hare = hare.next().next();
            steps++;
            t.set("steps", steps);
            nodes.pointer("tortoise", tortoise);
            nodes.pointer("hare", hare);
            if (tortoise == hare) {
                met = true;
                break;
            }
        }
        if (!met) {
            t.note("The hare reached the end of the list: there is no cycle");
            return new Cycle(null, 0);
        }
        hare.mark("pivot");
        t.note("They meet inside the cycle");

        // Phase 2: from the head and from the meeting point, at the same speed, they meet at the start.
        tortoise = head;
        nodes.pointer("tortoise", tortoise);
        while (tortoise != hare) {
            tortoise = tortoise.next();
            hare = hare.next();
            nodes.pointer("tortoise", tortoise);
            nodes.pointer("hare", hare);
        }
        TracedNode start = tortoise;
        start.mark("target");
        nodes.drop("tortoise");

        // Phase 3: walk once round the cycle to measure it.
        int length = 1;
        t.set("length", length);
        hare = start.next();
        nodes.pointer("hare", hare);
        while (hare != start) {
            hare.mark("path");
            length++;
            t.set("length", length);
            hare = hare.next();
            nodes.pointer("hare", hare);
        }
        nodes.drop("hare");
        return new Cycle(start, length);
    }

    /** Link the values into a list; the last node links back to node cycleStart, if it is not -1. */
    public static TracedNode build(TracedNodes nodes, int[] values, int cycleStart) {
        List<TracedNode> created = new ArrayList<>();
        for (int value : values) {
            created.add(nodes.create(value));
        }
        for (int i = 0; i + 1 < created.size(); i++) {
            created.get(i).setNext(created.get(i + 1));
        }
        if (created.isEmpty()) {
            return null;
        }
        nodes.pointer("head", created.get(0));
        if (cycleStart >= 0) {
            created.get(created.size() - 1).setNext(created.get(cycleStart));
        }
        return created.get(0);
    }

    public static void run(Json input, Tracer t) {
        TracedNodes nodes = t.nodes("list", "list");
        TracedNode head = build(nodes, input.get("values").asIntArray(), input.get("cycle_start").asInt());
        findCycle(nodes, t, head);
    }
}
