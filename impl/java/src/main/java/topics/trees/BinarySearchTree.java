// A binary search tree: smaller keys to the left of every node, larger keys to the right.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.List;

public final class BinarySearchTree {
    private final TracedNodes nodes;
    private TracedNode root;

    public BinarySearchTree(Tracer t) {
        nodes = t.nodes("tree", "tree");
    }

    /** Add a key. Returns false if it was already there. */
    public boolean insert(int key) {
        if (root == null) {
            root = nodes.create(key);
            nodes.pointer("root", root);
            return true;
        }
        TracedNode cur = root;
        while (true) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key == here) {
                nodes.drop("cur");
                return false;
            }
            if (key < here) {
                if (cur.left() == null) {
                    cur.setLeft(nodes.create(key));
                    break;
                }
                cur = cur.left();
            } else {
                if (cur.right() == null) {
                    cur.setRight(nodes.create(key));
                    break;
                }
                cur = cur.right();
            }
        }
        nodes.drop("cur");
        return true;
    }

    /** Is the key in the tree? Each comparison discards one whole subtree. */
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

    /** Remove a key. Returns false if it was not there. */
    public boolean remove(int key) {
        TracedNode parent = null;
        TracedNode cur = root;
        while (cur != null) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key == here) {
                break;
            }
            parent = cur;
            cur = key < here ? cur.left() : cur.right();
        }
        if (cur == null) {
            nodes.drop("cur");
            return false;
        }

        if (cur.left() != null && cur.right() != null) {
            // Two children: copy up the next larger key, then remove the node it came from.
            parent = cur;
            TracedNode successor = cur.right();
            nodes.pointer("successor", successor);
            while (successor.left() != null) {
                parent = successor;
                successor = successor.left();
                nodes.pointer("successor", successor);
            }
            int moved = successor.value();
            cur.setValue(moved);
            cur = successor;
            nodes.drop("successor");
            nodes.pointer("cur", cur);
        }

        // Now cur has at most one child, which takes its place.
        TracedNode child = cur.left() != null ? cur.left() : cur.right();
        if (parent == null) {
            root = child;
            nodes.pointer("root", root);
        } else if (parent.left() == cur) {
            parent.setLeft(child);
        } else {
            parent.setRight(child);
        }
        nodes.drop("cur");
        nodes.free(cur);
        return true;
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
        BinarySearchTree tree = new BinarySearchTree(t);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int key = operation.get(1).asInt();
            switch (name) {
                case "insert" -> tree.insert(key);
                case "contains" -> tree.contains(key);
                case "remove" -> tree.remove(key);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
