// An AVL tree: a binary search tree that rotates after every insert to stay balanced.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.List;

public final class AvlTree {
    private final Tracer t;
    private final TracedNodes nodes;
    private final List<Integer> heights = new ArrayList<>();  // levels in the subtree under each node, by node id
    private TracedNode root;

    public AvlTree(Tracer t) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
    }

    public TracedNode root() {
        return root;
    }

    /** Add a key and restore the balance. Returns false if it was already there. */
    public boolean insert(int key) {
        if (root == null) {
            root = create(key);
            nodes.pointer("root", root);
            return true;
        }
        // Walk down as in any binary search tree, remembering the path.
        Deque<TracedNode> path = new ArrayDeque<>();
        TracedNode cur = root;
        while (true) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key == here) {
                nodes.drop("cur");
                return false;
            }
            path.push(cur);
            if (key < here) {
                if (cur.left() == null) {
                    cur.setLeft(create(key));
                    break;
                }
                cur = cur.left();
            } else {
                if (cur.right() == null) {
                    cur.setRight(create(key));
                    break;
                }
                cur = cur.right();
            }
        }
        nodes.drop("cur");

        // Walk back up the path: only these nodes have a subtree that grew.
        while (!path.isEmpty()) {
            TracedNode node = path.pop();
            TracedNode top = rebalance(node);
            if (top != node) {
                // A rotation put another node on top of this subtree: tell whoever points to it.
                if (path.isEmpty()) {
                    root = top;
                    nodes.pointer("root", root);
                } else if (path.peek().left() == node) {
                    path.peek().setLeft(top);
                } else {
                    path.peek().setRight(top);
                }
                node.mark("idle");
            }
        }
        return true;
    }

    /** Rotate if one side of the node is two levels taller. Returns the top of the subtree. */
    private TracedNode rebalance(TracedNode node) {
        updateHeight(node);
        int balance = height(node.left()) - height(node.right());
        if (balance > 1) {
            node.mark("active");
            TracedNode child = node.left();
            if (height(child.left()) >= height(child.right())) {
                t.note("Left-left case: rotate right at " + node.peek());
            } else {
                t.note("Left-right case: rotate left at " + child.peek() + ", then right at " + node.peek());
                child = rotateLeft(child);
                node.setLeft(child);
            }
            return rotateRight(node);
        }
        if (balance < -1) {
            node.mark("active");
            TracedNode child = node.right();
            if (height(child.right()) >= height(child.left())) {
                t.note("Right-right case: rotate left at " + node.peek());
            } else {
                t.note("Right-left case: rotate right at " + child.peek() + ", then left at " + node.peek());
                child = rotateRight(child);
                node.setRight(child);
            }
            return rotateLeft(node);
        }
        return node;
    }

    /** Lift the left child above the node. The caller links the returned node in its place. */
    private TracedNode rotateRight(TracedNode node) {
        TracedNode pivot = node.left();
        node.setLeft(pivot.right());  // the keys between the two change sides
        pivot.setRight(node);
        updateHeight(node);
        updateHeight(pivot);
        return pivot;
    }

    /** Lift the right child above the node. The caller links the returned node in its place. */
    private TracedNode rotateLeft(TracedNode node) {
        TracedNode pivot = node.right();
        node.setRight(pivot.left());  // the keys between the two change sides
        pivot.setLeft(node);
        updateHeight(node);
        updateHeight(pivot);
        return pivot;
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

    /** A new leaf. Its subtree is one level tall. */
    private TracedNode create(int key) {
        heights.add(1);
        TracedNode node = nodes.create(key);
        node.note("h=1");
        return node;
    }

    /** The number of levels in the subtree under the node; 0 for an empty subtree. */
    public int height(TracedNode node) {
        return node == null ? 0 : heights.get(node.id());
    }

    private void updateHeight(TracedNode node) {
        int height = 1 + Math.max(height(node.left()), height(node.right()));
        if (height != heights.get(node.id())) {
            heights.set(node.id(), height);
            node.note("h=" + height);
        }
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
        AvlTree tree = new AvlTree(t);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int key = operation.get(1).asInt();
            switch (name) {
                case "insert" -> tree.insert(key);
                case "contains" -> tree.contains(key);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
