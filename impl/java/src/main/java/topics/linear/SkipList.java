// A skip list: a sorted linked list with express lanes, built by tossing coins.
package topics.linear;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * Sorted keys in a linked list where some nodes also link far ahead.
 *
 * <p>Every node is on level 0. Each node is also on level 1 with probability one half, on
 * level 2 with probability one quarter, and so on, decided by coin tosses when it is made.
 */
public final class SkipList {
    // The name of the link at each level. Level 0 is the ordinary list; the others are express lanes.
    private static final String[] LINKS = {"next", "L1", "L2", "L3"};

    private final Tracer t;
    private final int maxHeight;
    private final Prng prng;
    private final TracedNodes nodes;
    private final TracedNode head;
    private int height = 1;  // the number of levels in use

    public SkipList(Tracer t, int maxHeight, Prng prng) {
        this.t = t;
        this.maxHeight = maxHeight;
        this.prng = prng;
        nodes = t.nodes("list", "list");
        // A node before every key, tall enough to start every lane.
        head = nodes.create(0, "start");
        nodes.pointer("head", head);
    }

    /** At each level, the last node whose key is less than {@code key}. Found from the top lane down. */
    private TracedNode[] predecessors(int key) {
        TracedNode[] before = new TracedNode[maxHeight];
        Arrays.fill(before, head);
        TracedNode cur = head;
        nodes.pointer("cur", cur);
        for (int level = height - 1; level >= 0; level--) {
            t.set("level", level);
            TracedNode ahead = cur.child(LINKS[level]);
            while (ahead != null && ahead.value() < key) {
                cur = ahead;
                nodes.pointer("cur", cur);
                ahead = cur.child(LINKS[level]);
            }
            before[level] = cur;
        }
        return before;
    }

    public boolean contains(int key) {
        TracedNode[] before = predecessors(key);
        TracedNode ahead = before[0].next();
        nodes.drop("cur");
        return ahead != null && ahead.peek() == key;
    }

    /** Add a key at a height chosen by coin tosses. Returns false if it was already there. */
    public boolean insert(int key) {
        TracedNode[] before = predecessors(key);
        TracedNode ahead = before[0].next();
        if (ahead != null && ahead.peek() == key) {
            nodes.drop("cur");
            return false;
        }
        int tossed = tossHeight();
        t.set("height", tossed);
        if (tossed > height) {
            height = tossed;  // the lanes above start at the head, which `before` already holds
        }
        TracedNode node = nodes.create(key);
        for (int level = 0; level < tossed; level++) {
            TracedNode after = before[level].child(LINKS[level]);
            if (after != null) {
                node.setChild(LINKS[level], after);
            }
            before[level].setChild(LINKS[level], node);
        }
        nodes.drop("cur");
        return true;
    }

    /** Unlink a key from every lane it is on. Returns false if it was not there. */
    public boolean remove(int key) {
        TracedNode[] before = predecessors(key);
        TracedNode target = before[0].next();
        if (target == null || target.peek() != key) {
            nodes.drop("cur");
            return false;
        }
        for (int level = 0; level < height; level++) {
            if (before[level].child(LINKS[level]) != target) {
                break;
            }
            before[level].setChild(LINKS[level], target.child(LINKS[level]));
        }
        nodes.free(target);
        while (height > 1 && head.child(LINKS[height - 1]) == null) {
            height--;
        }
        nodes.drop("cur");
        return true;
    }

    /** One level, and one more for each head tossed in a row, up to the limit. */
    private int tossHeight() {
        int tossed = 1;
        while (tossed < maxHeight && prng.nextInt(2) == 1) {
            tossed++;
        }
        return tossed;
    }

    /** The keys in increasing order, untraced. */
    public List<Integer> toList() {
        List<Integer> keys = new ArrayList<>();
        for (TracedNode node = head.next(); node != null; node = node.next()) {
            keys.add(node.peek());
        }
        return keys;
    }

    public static void run(Json input, Tracer t) {
        SkipList items = new SkipList(t, input.get("max_height").asInt(), new Prng(input.get("seed").asLong()));
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int key = operation.get(1).asInt();
            switch (name) {
                case "insert" -> items.insert(key);
                case "contains" -> items.contains(key);
                case "remove" -> items.remove(key);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
