// A red-black tree: a binary search tree kept balanced by colouring nodes and a few rotations.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Keys in a binary search tree that obeys the red-black rules.
 *
 * <ol>
 *   <li>Every node is red or black, and the root is black.
 *   <li>A red node never has a red child.
 *   <li>Every path from the root down to an empty place passes the same number of black nodes.
 * </ol>
 */
public final class RedBlackTree {
    private static final String RED = "red";
    private static final String BLACK = "black";

    private final Tracer t;
    private final TracedNodes nodes;
    private final List<Boolean> red = new ArrayList<>();  // the colour of each node, by node id
    private TracedNode root;

    public RedBlackTree(Tracer t) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
    }

    public TracedNode root() {
        return root;
    }

    /** Add a key and repair the colours. Returns false if it was already there. */
    public boolean insert(int key) {
        if (root == null) {
            root = create(key);
            nodes.pointer("root", root);
            paint(root, BLACK);
            return true;
        }
        // Walk down as in any binary search tree, remembering the path.
        List<TracedNode> path = new ArrayList<>();
        TracedNode cur = root;
        TracedNode node;
        while (true) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key == here) {
                nodes.drop("cur");
                return false;
            }
            path.add(cur);
            if (key < here) {
                if (cur.left() == null) {
                    node = create(key);
                    cur.setLeft(node);
                    break;
                }
                cur = cur.left();
            } else {
                if (cur.right() == null) {
                    node = create(key);
                    cur.setRight(node);
                    break;
                }
                cur = cur.right();
            }
        }
        nodes.drop("cur");
        repair(node, path);
        return true;
    }

    /** {@code node} is red. While its parent is red too, push the problem up or rotate it away. */
    private void repair(TracedNode node, List<TracedNode> path) {
        while (!path.isEmpty() && isRed(path.get(path.size() - 1))) {
            TracedNode parent = path.remove(path.size() - 1);
            TracedNode grandparent = path.remove(path.size() - 1);  // exists and is black: a red parent is never the root
            boolean onLeft = grandparent.left() == parent;
            TracedNode uncle = onLeft ? grandparent.right() : grandparent.left();
            if (isRed(uncle)) {
                t.note(node.peek() + " and its parent " + parent.peek() + " are both red, and the uncle " + uncle.peek()
                        + " is red: recolour and move up");
                paint(parent, BLACK);
                paint(uncle, BLACK);
                paint(grandparent, RED);
                node = grandparent;
                continue;
            }
            TracedNode top;
            if (onLeft) {
                if (parent.right() == node) {
                    t.note(node.peek() + " and its parent " + parent.peek() + " are both red, the uncle is black, and "
                            + node.peek() + " is on the inside: rotate left at " + parent.peek() + " first");
                    grandparent.setLeft(rotateLeft(parent));
                    parent = node;
                }
                t.note("Rotate right at " + grandparent.peek() + " and swap the colours of " + parent.peek() + " and "
                        + grandparent.peek());
                top = rotateRight(grandparent);
            } else {
                if (parent.left() == node) {
                    t.note(node.peek() + " and its parent " + parent.peek() + " are both red, the uncle is black, and "
                            + node.peek() + " is on the inside: rotate right at " + parent.peek() + " first");
                    grandparent.setRight(rotateRight(parent));
                    parent = node;
                }
                t.note("Rotate left at " + grandparent.peek() + " and swap the colours of " + parent.peek() + " and "
                        + grandparent.peek());
                top = rotateLeft(grandparent);
            }
            // A rotation put another node on top of this subtree: tell whoever points to it.
            if (path.isEmpty()) {
                root = top;
                nodes.pointer("root", root);
            } else if (path.get(path.size() - 1).left() == grandparent) {
                path.get(path.size() - 1).setLeft(top);
            } else {
                path.get(path.size() - 1).setRight(top);
            }
            paint(parent, BLACK);
            paint(grandparent, RED);
            return;
        }
        if (path.isEmpty() && isRed(node)) {
            t.note(node.peek() + " is the root: colour it black");
            paint(node, BLACK);
        }
    }

    /** Lift the left child above {@code node}. The caller links the returned node in its place. */
    private static TracedNode rotateRight(TracedNode node) {
        TracedNode pivot = node.left();
        node.setLeft(pivot.right());  // the keys between the two change sides
        pivot.setRight(node);
        return pivot;
    }

    /** Lift the right child above {@code node}. The caller links the returned node in its place. */
    private static TracedNode rotateLeft(TracedNode node) {
        TracedNode pivot = node.right();
        node.setRight(pivot.left());  // the keys between the two change sides
        pivot.setLeft(node);
        return pivot;
    }

    /** Is the key in the tree? The same search as in any binary search tree; colours play no part. */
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

    /** A new leaf. It is red, which leaves the count of black nodes on every path as it was. */
    private TracedNode create(int key) {
        red.add(true);
        TracedNode node = nodes.create(key);
        node.colour(RED);
        return node;
    }

    /** An empty place counts as black. */
    public boolean isRed(TracedNode node) {
        return node != null && red.get(node.id());
    }

    private void paint(TracedNode node, String colour) {
        red.set(node.id(), colour.equals(RED));
        node.colour(colour);
    }

    public static void run(Json input, Tracer t) {
        RedBlackTree tree = new RedBlackTree(t);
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
