// A splay tree: a binary search tree that rotates every key it touches up to the root.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.List;

/**
 * Keys in a binary search tree with no balance information at all.
 *
 * <p>Every operation ends by splaying: the node it reached is rotated to the root, two levels
 * at a time. Keys used recently are therefore near the top, and a long path gets about
 * half as long each time it is walked.
 */
public final class SplayTree {
    private final Tracer t;
    private final TracedNodes nodes;
    private TracedNode root;

    public SplayTree(Tracer t) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
    }

    public TracedNode root() {
        return root;
    }

    /** Is the key in the tree? Either way, the last node on the walk becomes the root. */
    public boolean contains(int key) {
        if (root == null) {
            return false;
        }
        List<TracedNode> path = descend(key);
        boolean found = last(path).peek() == key;
        if (!found) {
            t.note(key + " is not in the tree: splay the last node on the way, " + last(path).peek());
        }
        splay(path, 0);
        return found;
    }

    /** Add a key as a leaf and splay it to the root. Returns false if it was already there. */
    public boolean insert(int key) {
        if (root == null) {
            root = nodes.create(key);
            nodes.pointer("root", root);
            return true;
        }
        List<TracedNode> path = descend(key);
        TracedNode last = last(path);
        boolean added = last.peek() != key;
        if (added) {
            TracedNode node = nodes.create(key);
            if (key < last.peek()) {
                last.setLeft(node);
            } else {
                last.setRight(node);
            }
            path.add(node);
            nodes.pointer("cur", node);
        }
        splay(path, 0);
        return added;
    }

    /** Splay the key to the root, cut the root out and join its two subtrees. False if it was not there. */
    public boolean remove(int key) {
        if (root == null) {
            return false;
        }
        List<TracedNode> path = descend(key);
        boolean found = last(path).peek() == key;
        if (!found) {
            t.note(key + " is not in the tree: splay the last node on the way, " + last(path).peek());
        }
        splay(path, 0);
        if (!found) {
            return false;
        }
        TracedNode old = root;
        if (old.left() == null) {
            t.note("Remove the root " + key + ": nothing is smaller, so its right subtree is the whole tree");
            root = old.right();
        } else {
            t.note("Remove the root " + key + ": splay the largest smaller key to the top of the left subtree, "
                + "then hang the right subtree from it");
            path = new ArrayList<>();
            path.add(old);
            TracedNode cur = old.left();
            while (cur != null) {
                nodes.pointer("cur", cur);
                path.add(cur);
                cur = cur.right();
            }
            splay(path, 1);
            TracedNode top = old.left();  // the largest key on the left: it has no right child
            if (old.right() != null) {
                top.setRight(old.right());
            }
            root = top;
        }
        nodes.pointer("root", root);
        nodes.free(old);
        return true;
    }

    /** Walk down towards the key. The path ends at its node, or at the last node before the walk fell off. */
    private List<TracedNode> descend(int key) {
        List<TracedNode> path = new ArrayList<>();
        TracedNode cur = root;
        while (cur != null) {
            nodes.pointer("cur", cur);
            path.add(cur);
            int here = cur.value();
            if (key == here) {
                break;
            }
            cur = key < here ? cur.left() : cur.right();
        }
        t.set("depth", path.size() - 1);
        return path;
    }

    /** Rotate the last node of the path up until only the first {@code keep} nodes of the path are above it. */
    private void splay(List<TracedNode> path, int keep) {
        TracedNode node = pop(path);
        while (path.size() > keep) {
            TracedNode parent = pop(path);
            if (path.size() == keep) {
                String side = parent.left() == node ? "right" : "left";
                t.note("Zig: " + node.peek() + " is one level below the top: a single rotation, " + side + " at "
                    + parent.peek());
                rotateUp(node, parent, path.isEmpty() ? null : last(path));
                break;
            }
            TracedNode grand = pop(path);
            TracedNode above = path.isEmpty() ? null : last(path);
            boolean nodeIsLeft = parent.left() == node;
            boolean parentIsLeft = grand.left() == parent;
            if (nodeIsLeft == parentIsLeft) {
                String side = nodeIsLeft ? "right" : "left";
                t.note("Zig-zig: " + node.peek() + " and its parent " + parent.peek() + " are both "
                    + (nodeIsLeft ? "left" : "right") + " children: rotate " + side + " at " + grand.peek() + ", then "
                    + side + " at " + parent.peek());
                rotateUp(parent, grand, above);
                rotateUp(node, parent, above);
            } else {
                String first = nodeIsLeft ? "right" : "left";
                String second = nodeIsLeft ? "left" : "right";
                t.note("Zig-zag: " + node.peek() + " is a " + (nodeIsLeft ? "left" : "right") + " child and its parent "
                    + parent.peek() + " a " + (parentIsLeft ? "left" : "right") + " child: rotate " + first + " at "
                    + parent.peek() + ", then " + second + " at " + grand.peek());
                rotateUp(node, parent, grand);
                rotateUp(node, grand, above);
            }
        }
        nodes.drop("cur");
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

    private static TracedNode last(List<TracedNode> path) {
        return path.get(path.size() - 1);
    }

    private static TracedNode pop(List<TracedNode> path) {
        return path.remove(path.size() - 1);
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
        SplayTree tree = new SplayTree(t);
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
