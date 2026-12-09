// A treap: a binary search tree by key that is at the same time a heap by random priority.
package topics.trees;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.List;

/**
 * Keys in a binary search tree in which every node also has a random priority.
 *
 * <p>Two orders hold at once. By key it is a search tree: smaller keys to the left, larger
 * to the right. By priority it is a heap: no node has a higher priority than its parent.
 * The keys and priorities together fix the shape, whatever order the keys arrive in.
 */
public final class Treap {
    private static final int PRIORITY_BOUND = 100;  // priorities are drawn below this: small enough to read beside a node

    private final Tracer t;
    private final Prng prng;
    private final TracedNodes nodes;
    private final List<Integer> priorities = new ArrayList<>();  // the priority of each node, by node id
    private TracedNode root;

    public Treap(Tracer t, Prng prng) {
        this.t = t;
        this.prng = prng;
        nodes = t.nodes("tree", "tree");
    }

    public TracedNode root() {
        return root;
    }

    /** Add a key as a leaf, then rotate it up while it outranks its parent. False if it was there. */
    public boolean insert(int key) {
        if (root == null) {
            root = create(key);
            nodes.pointer("root", root);
            return true;
        }
        // Walk down as in any binary search tree, remembering the path.
        List<TracedNode> path = new ArrayList<>();
        TracedNode cur = root;
        while (cur != null) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key == here) {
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

        // The search-tree order holds. Restore the heap order: a rotation keeps the first and mends the second.
        while (!path.isEmpty() && priority(node) > priority(path.get(path.size() - 1))) {
            TracedNode parent = path.remove(path.size() - 1);
            String side = parent.left() == node ? "right" : "left";
            t.note(node.peek() + " has priority " + priority(node) + ", higher than " + priority(parent)
                + " of its parent " + parent.peek() + ": rotate " + side + " at " + parent.peek());
            rotateUp(node, parent, path.isEmpty() ? null : path.get(path.size() - 1));
        }
        nodes.drop("cur");
        return true;
    }

    /** Rotate the key's node down until it is a leaf, then cut it off. False if it was not there. */
    public boolean remove(int key) {
        if (root == null) {
            return false;
        }
        TracedNode parent = null;
        TracedNode node = root;
        while (node != null) {
            nodes.pointer("cur", node);
            int here = node.value();
            if (key == here) {
                break;
            }
            parent = node;
            node = key < here ? node.left() : node.right();
        }
        if (node == null) {
            nodes.drop("cur");
            return false;
        }

        // Each rotation lifts the child with the higher priority, so the heap order holds everywhere else.
        while (node.left() != null || node.right() != null) {
            TracedNode child;
            if (node.right() == null) {
                child = node.left();
                t.note("Remove " + key + ": lift " + child.peek() + ", its only child");
            } else if (node.left() == null) {
                child = node.right();
                t.note("Remove " + key + ": lift " + child.peek() + ", its only child");
            } else {
                child = priority(node.left()) >= priority(node.right()) ? node.left() : node.right();
                t.note("Remove " + key + ": lift " + child.peek() + ", the child with the higher priority ("
                    + priority(node.left()) + " on the left, " + priority(node.right()) + " on the right)");
            }
            rotateUp(child, node, parent);
            parent = child;
        }
        if (parent == null) {
            root = null;
            nodes.pointer("root", root);
        } else if (parent.left() == node) {
            parent.setLeft(null);
        } else {
            parent.setRight(null);
        }
        nodes.drop("cur");
        nodes.free(node);
        return true;
    }

    /** Is the key in the tree? The same search as in any binary search tree. */
    public boolean contains(int key) {
        if (root == null) {
            return false;
        }
        TracedNode cur = root;
        boolean found = false;
        while (cur != null && !found) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key == here) {
                found = true;
            } else if (key < here) {
                cur = cur.left();
            } else {
                cur = cur.right();
            }
        }
        nodes.drop("cur");
        return found;
    }

    /** Rotate the node over its parent, then hang it where the parent was: under {@code above}, or as the root. */
    private void rotateUp(TracedNode node, TracedNode parent, TracedNode above) {
        if (parent.left() == node) {
            parent.setLeft(node.right());  // the keys between the two change sides
            node.setRight(parent);
        } else {
            parent.setRight(node.left());  // the keys between the two change sides
            node.setLeft(parent);
        }
        if (above == null) {
            root = node;
            nodes.pointer("root", root);
        } else if (above.left() == parent) {
            above.setLeft(node);
        } else {
            above.setRight(node);
        }
    }

    /** A new node with the next random priority, shown beside it. */
    private TracedNode create(int key) {
        int priority = prng.nextInt(PRIORITY_BOUND);
        priorities.add(priority);
        TracedNode node = nodes.create(key);
        node.note("p=" + priority);
        return node;
    }

    public int priority(TracedNode node) {
        return priorities.get(node.id());
    }

    /** The number of levels in the tree, untraced. */
    public int height() {
        return height(root);
    }

    private static int height(TracedNode node) {
        return node == null ? 0 : 1 + Math.max(height(node.left()), height(node.right()));
    }

    /** The keys in increasing order, untraced. */
    public List<Integer> toList() {
        List<Integer> keys = new ArrayList<>();
        Deque<TracedNode> stack = new ArrayDeque<>();
        TracedNode node = root;
        while (!stack.isEmpty() || node != null) {
            while (node != null) {
                stack.push(node);
                node = node.left();
            }
            node = stack.pop();
            keys.add(node.peek());
            node = node.right();
        }
        return keys;
    }

    public static void run(Json input, Tracer t) {
        Treap tree = new Treap(t, new Prng(input.get("seed").asLong()));
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int key = operation.get(1).asInt();
            switch (name) {
                case "insert" -> tree.insert(key);
                case "contains" -> tree.contains(key);
                case "remove" -> tree.remove(key);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
            t.set("height", tree.height());
        }
    }
}
