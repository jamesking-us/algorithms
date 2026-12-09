// An AA tree: a balanced binary search tree that keeps a level in each node and repairs it with skew and split.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Keys in a binary search tree that obeys Andersson's level rules.
 *
 * <ol>
 *   <li>A leaf has level 1.
 *   <li>A left child has a level one less than its parent's.
 *   <li>A right child has the same level as its parent or one less; a right grandchild has a smaller
 *       level than its grandparent.
 *   <li>A node above level 1 has two children.
 * </ol>
 *
 * <p>A right child on its parent's level is a horizontal link: the two nodes together are a 3-node of
 * a 2-3 tree. Drawn red, such children make the tree a red-black tree in which only right children may
 * be red.
 */
public final class AaTree {
    private final Tracer t;
    private final TracedNodes nodes;
    private final List<Integer> level = new ArrayList<>(); // the level of each node, by node id
    private final List<Boolean> red = new ArrayList<>(); // how each node is painted, by node id
    private TracedNode root;

    public AaTree(Tracer t) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
    }

    /** An empty place is level 0. */
    private int levelOf(TracedNode node) {
        return node == null ? 0 : level.get(node.id());
    }

    /** Add a key as a new leaf, then skew and split every node on the way back up. False if it was there. */
    public boolean insert(int key) {
        int count = level.size();
        TracedNode top = insertAt(root, key);
        nodes.drop("cur");
        if (top != root) {
            root = top;
            nodes.pointer("root", root);
        }
        paint(root, 0);
        return level.size() > count;
    }

    /** Insert into the subtree under {@code node}, and return the node now at the top of that subtree. */
    private TracedNode insertAt(TracedNode node, int key) {
        if (node == null) {
            return create(key);
        }
        nodes.pointer("cur", node);
        int here = node.value();
        if (key == here) {
            return node;
        }
        if (key < here) {
            TracedNode child = insertAt(node.left(), key);
            if (child != node.left()) {
                node.setLeft(child);
            }
        } else {
            TracedNode child = insertAt(node.right(), key);
            if (child != node.right()) {
                node.setRight(child);
            }
        }
        nodes.pointer("cur", node);
        node = skew(node);
        node = split(node);
        return node;
    }

    /** A left child on its parent's level is a horizontal link pointing the wrong way: rotate right. */
    private TracedNode skew(TracedNode node) {
        TracedNode left = node.left();
        if (left == null || levelOf(left) != levelOf(node)) {
            return node;
        }
        t.note("Skew: " + left.peek() + " is a left child on the level of " + node.peek() + ": rotate right");
        node.setLeft(left.right());
        left.setRight(node);
        return left;
    }

    /** Two horizontal links in a row make a 4-node: rotate left and lift the middle node a level. */
    private TracedNode split(TracedNode node) {
        TracedNode right = node.right();
        if (right == null || levelOf(right.right()) != levelOf(node)) {
            return node;
        }
        t.note("Split: " + node.peek() + ", " + right.peek() + " and " + right.right().peek()
                + " are on one level: rotate left and lift " + right.peek());
        node.setRight(right.left());
        right.setLeft(node);
        level.set(right.id(), level.get(right.id()) + 1);
        right.note("L" + level.get(right.id()));
        return right;
    }

    /** Is the key in the tree? The search of any binary search tree; levels play no part. */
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

    /** A new leaf, on level 1 like the leaf above it: a horizontal link, so it starts red. */
    private TracedNode create(int key) {
        TracedNode node = nodes.create(key);
        level.add(1);
        red.add(true);
        node.note("L1");
        node.colour("red");
        return node;
    }

    /** Paint red each node on the level of its parent, and black every other, where that has changed. */
    private void paint(TracedNode node, int above) {
        if (node == null) {
            return;
        }
        boolean isRed = level.get(node.id()) == above;
        if (isRed != red.get(node.id())) {
            red.set(node.id(), isRed);
            node.colour(isRed ? "red" : "black");
        }
        paint(node.left(), level.get(node.id()));
        paint(node.right(), level.get(node.id()));
    }

    public static void run(Json input, Tracer t) {
        AaTree tree = new AaTree(t);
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
