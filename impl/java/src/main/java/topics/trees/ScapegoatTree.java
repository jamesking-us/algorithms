// A scapegoat tree: a binary search tree that rebuilds a whole subtree, perfectly balanced, when a key lands too deep.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Keys in a binary search tree that stores nothing in its nodes but the keys.
 *
 * <p>With alpha = 2/3, a node is unbalanced when one of its children holds more than 2/3 of the keys
 * under it. Inserting walks down as in any search tree. If the new key ends deeper than log base 3/2
 * of the number of keys, some node on the way down must be unbalanced: walking back up and counting
 * subtree sizes finds one, the scapegoat, and its whole subtree is rebuilt perfectly balanced. Laid
 * out in order, the keys of the subtree fill the array below the tree; the middle one becomes the top
 * and each half is rebuilt the same way.
 */
public final class ScapegoatTree {
    private final Tracer t;
    private final TracedNodes nodes;
    private final TracedArray order;
    private final int capacity;
    private TracedNode root;
    private int size;

    public ScapegoatTree(Tracer t, int capacity) {
        this.t = t;
        this.nodes = t.nodes("tree", "tree");
        this.order = t.array("keys", new int[capacity]);
        this.capacity = capacity;
        order.extent(0, capacity);
    }

    /** The largest h with 1.5^h <= size: no key may be deeper than this. Worked in whole numbers, as 3^h <= size * 2^h. */
    static int depthLimit(int size) {
        int h = 0;
        long threes = 1;
        long twos = 1;
        while (threes * 3 <= size * twos * 2) {
            threes *= 3;
            twos *= 2;
            h++;
        }
        return h;
    }

    /** Is the key in the tree? The search of any binary search tree. */
    public boolean contains(int key) {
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

    /** Add a key as a new leaf; if it is too deep, rebuild the subtree of a scapegoat above it. False if it was there. */
    public boolean insert(int key) {
        if (root == null) {
            root = nodes.create(key);
            nodes.pointer("root", root);
            size = 1;
            t.set("size", size);
            return true;
        }
        List<TracedNode> path = new ArrayList<>();
        TracedNode node = null;
        TracedNode cur = root;
        while (node == null) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key == here) {
                nodes.drop("cur");
                return false;
            }
            path.add(cur);
            if (key < here) {
                if (cur.left() == null) {
                    node = nodes.create(key);
                    cur.setLeft(node);
                }
                cur = cur.left();
            } else {
                if (cur.right() == null) {
                    node = nodes.create(key);
                    cur.setRight(node);
                }
                cur = cur.right();
            }
        }
        nodes.drop("cur");
        size++;
        int depth = path.size();
        int limit = depthLimit(size);
        t.set("size", size);
        t.set("depth", depth);
        t.set("depth limit", limit);
        if (depth > limit) {
            t.note(key + " is at depth " + depth + ", deeper than " + limit + ", the limit for " + size
                    + " keys: find a scapegoat");
            findScapegoat(node, path);
        }
        return true;
    }

    /** Walk up from the new node, counting subtree sizes, to the first node with a child of more than 2/3 of its size. */
    private void findScapegoat(TracedNode node, List<TracedNode> path) {
        TracedNode child = node;
        int childSize = 1;
        for (int k = path.size() - 1; k >= 0; k--) {
            TracedNode parent = path.get(k);
            TracedNode sibling = parent.left() == child ? parent.right() : parent.left();
            int parentSize = childSize + count(sibling) + 1;
            parent.note("n=" + parentSize);
            if (3 * childSize > 2 * parentSize) {
                t.note(parent.peek() + " is the scapegoat: " + childSize + " of the " + parentSize
                        + " keys under it are on one side, more than 2/3");
                parent.mark("pivot");
                TracedNode above = k > 0 ? path.get(k - 1) : null;
                rebuild(parent, above, parentSize);
                for (int j = k; j < path.size(); j++) {
                    path.get(j).note("");
                }
                return;
            }
            child = parent;
            childSize = parentSize;
        }
    }

    /** The number of keys in a subtree, untraced: a real scapegoat tree counts them by walking it. */
    private static int count(TracedNode node) {
        return node == null ? 0 : 1 + count(node.left()) + count(node.right());
    }

    /** Take the subtree under {@code top} apart into a row of keys in order, then build it again, perfectly balanced. */
    private void rebuild(TracedNode top, TracedNode above, int size) {
        boolean onLeft = above != null && above.left() == top;
        if (above != null) {
            if (onLeft) {
                above.setLeft(null);
            } else {
                above.setRight(null);
            }
        }
        List<TracedNode> flat = new ArrayList<>();
        flatten(top, flat);
        TracedNode newTop = build(flat, 0, size - 1);
        order.range("part", 1, 0);
        top.mark("idle");
        if (above == null) {
            root = newTop;
            nodes.pointer("root", root);
        } else if (onLeft) {
            above.setLeft(newTop);
        } else {
            above.setRight(newTop);
        }
        order.extent(0, capacity);
    }

    /** An in-order walk that writes each key into the array and unlinks its node. */
    private void flatten(TracedNode node, List<TracedNode> flat) {
        TracedNode left = node.left();
        TracedNode right = node.right();
        if (left != null) {
            node.setLeft(null);
            flatten(left, flat);
        }
        order.set(flat.size(), node.peek());
        flat.add(node);
        if (right != null) {
            node.setRight(null);
            flatten(right, flat);
        }
    }

    /** The middle key of flat[lo..hi] on top, and each half built the same way below it. */
    private TracedNode build(List<TracedNode> flat, int lo, int hi) {
        if (lo > hi) {
            return null;
        }
        order.range("part", lo, hi);
        int mid = (lo + hi) / 2;
        TracedNode node = flat.get(mid);
        TracedNode left = build(flat, lo, mid - 1);
        if (left != null) {
            node.setLeft(left);
        }
        TracedNode right = build(flat, mid + 1, hi);
        if (right != null) {
            node.setRight(right);
        }
        return node;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Scapegoat");
        int inserts = 0;
        for (Json operation : input.get("operations").asList()) {
            if (operation.get(0).asString().equals("insert")) {
                inserts++;
            }
        }
        ScapegoatTree tree = new ScapegoatTree(t, Math.max(1, inserts));
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int key = operation.get(1).asInt();
            if (name.equals("insert")) {
                tree.insert(key);
            } else if (name.equals("contains")) {
                tree.contains(key);
            }
        }
    }
}
