// An order statistic tree: a binary search tree in which every node knows the size of its subtree, so the k-th smallest key and the rank of a key are each one walk down.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Distinct integer keys in a binary search tree (not rebalanced), each node augmented with its subtree size.
 *
 * <p>size(node) = size(node.left) + 1 + size(node.right), shown beside each node as s=.
 * The keys smaller than a node's key within its subtree are exactly those in its left
 * subtree, so size(node.left) says where the node's key stands among them.
 */
public final class OrderStatisticTree {
    private final Tracer t;
    private final TracedNodes nodes;
    private final List<Integer> sizes = new ArrayList<>(); // the subtree size of each node, by node id
    private final List<TracedNode> marked = new ArrayList<>(); // nodes the last operation marked
    private TracedNode root;

    public OrderStatisticTree(Tracer t) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
        t.legend("visited", "Counted as smaller");
        t.legend("rejected", "Larger");
    }

    private int size(TracedNode node) {
        return node == null ? 0 : sizes.get(node.id());
    }

    private void setSize(TracedNode node, int size) {
        sizes.set(node.id(), size);
        node.note("s=" + size);
    }

    /** Add a key as a new leaf, then add one to the size of every node above it. False if it was there. */
    public boolean insert(int key) {
        clearMarks();
        if (root == null) {
            root = create(key);
            nodes.pointer("root", root);
            return true;
        }
        List<TracedNode> path = new ArrayList<>();
        TracedNode cur = root;
        while (cur != null) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key == here) {
                t.note(key + " is already stored: nothing changes");
                nodes.drop("cur");
                return false;
            }
            path.add(cur);
            cur = key < here ? cur.left() : cur.right();
        }
        TracedNode node = create(key);
        TracedNode last = path.get(path.size() - 1);
        if (key < last.peek()) {
            last.setLeft(node);
        } else {
            last.setRight(node);
        }
        nodes.pointer("cur", node);
        // Each node on the path now has one more key below it.
        for (int i = path.size() - 1; i >= 0; i--) {
            TracedNode above = path.get(i);
            nodes.pointer("cur", above);
            setSize(above, size(above) + 1);
        }
        nodes.drop("cur");
        return true;
    }

    /** The k-th smallest key, counting from 1, or null if there are fewer than k keys. */
    public Integer select(int k) {
        clearMarks();
        if (k < 1 || k > size(root)) {
            t.note("There are " + size(root) + " keys: no key is number " + k);
            return null;
        }
        t.set("k", k);
        TracedNode cur = root;
        while (true) {
            nodes.pointer("cur", cur);
            int smaller = size(cur.left()); // keys below cur that are smaller than cur's key
            if (k <= smaller) {
                mark(cur, "rejected"); // this key and all to its right are too large
                cur = cur.left();
            } else if (k == smaller + 1) {
                break;
            } else {
                if (cur.left() != null) {
                    mark(cur.left(), "visited");
                }
                mark(cur, "visited");
                k -= smaller + 1; // skip this node and its left subtree
                t.set("k", k);
                cur = cur.right();
            }
        }
        int key = cur.value();
        mark(cur, "path");
        nodes.drop("cur");
        return key;
    }

    /** The key's position in sorted order, counting from 1: one more than the number of smaller keys stored. */
    public int rank(int key) {
        clearMarks();
        int smaller = 0;
        t.set("smaller", smaller);
        boolean found = false;
        TracedNode cur = root;
        while (cur != null && !found) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key < here) {
                mark(cur, "rejected");
                cur = cur.left();
            } else {
                if (cur.left() != null) {
                    mark(cur.left(), "visited");
                }
                smaller += size(cur.left()); // the whole left subtree is smaller
                if (key == here) {
                    mark(cur, "path");
                    found = true;
                } else {
                    mark(cur, "visited");
                    smaller += 1;
                    cur = cur.right();
                }
                t.set("smaller", smaller);
            }
        }
        if (root != null) {
            nodes.drop("cur");
        }
        if (found) {
            t.note(key + " is number " + (smaller + 1) + " in sorted order");
        } else {
            t.note(key + " is not stored. " + smaller + " keys are smaller, so it would be number " + (smaller + 1));
        }
        return smaller + 1;
    }

    private TracedNode create(int key) {
        TracedNode node = nodes.create(key);
        sizes.add(1);
        node.note("s=1");
        return node;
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
        OrderStatisticTree tree = new OrderStatisticTree(t);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int argument = operation.get(1).asInt();
            switch (name) {
                case "insert" -> tree.insert(argument);
                case "select" -> tree.select(argument);
                case "rank" -> tree.rank(argument);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
