// Binary tree traversals: the four standard orders in which to visit every node of a tree.
package topics.trees;

import algoviz.Json;
import algoviz.TracedList;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.Deque;
import java.util.List;

public final class BinaryTreeTraversals {
    private final Tracer t;
    private final TracedNodes nodes;
    private final TracedList order;
    private final TracedNode root;

    /** Build the tree from its level order, with null wherever a child is missing. */
    public BinaryTreeTraversals(Tracer t, Json values) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
        order = t.list("order");
        List<Json> items = values.asList();
        if (items.isEmpty() || items.get(0).isNull()) {
            root = null;
            return;
        }
        root = nodes.create(items.get(0).asInt());
        nodes.pointer("root", root);
        Deque<TracedNode> parents = new ArrayDeque<>();  // nodes whose children have not been read yet
        parents.add(root);
        int i = 1;
        while (i < items.size() && !parents.isEmpty()) {
            TracedNode parent = parents.remove();
            if (!items.get(i).isNull()) {
                TracedNode child = nodes.create(items.get(i).asInt());
                parent.setLeft(child);
                parents.add(child);
            }
            i++;
            if (i < items.size() && !items.get(i).isNull()) {
                TracedNode child = nodes.create(items.get(i).asInt());
                parent.setRight(child);
                parents.add(child);
            }
            i++;
        }
    }

    public TracedNode root() {
        return root;
    }

    /** Write the node's value to the output. */
    public void visit(TracedNode node) {
        int value = node.value();
        order.append(value);
        node.mark("visited");
    }

    /** The node first, then everything to its left, then everything to its right. */
    public void preorder(TracedNode node) {
        if (node == null) {
            return;
        }
        t.enter("preorder", "node", node.peek());
        node.mark("active");
        visit(node);
        preorder(node.left());
        preorder(node.right());
        t.exit();
    }

    /** Everything to the left, then the node, then everything to its right. */
    public void inorder(TracedNode node) {
        if (node == null) {
            return;
        }
        t.enter("inorder", "node", node.peek());
        node.mark("active");
        inorder(node.left());
        visit(node);
        inorder(node.right());
        t.exit();
    }

    /** Everything to the left, then everything to the right, and the node last. */
    public void postorder(TracedNode node) {
        if (node == null) {
            return;
        }
        t.enter("postorder", "node", node.peek());
        node.mark("active");
        postorder(node.left());
        postorder(node.right());
        visit(node);
        t.exit();
    }

    /** Level by level from the top, each level from left to right. */
    public void levelorder() {
        if (root == null) {
            return;
        }
        TracedQueue queue = t.queue("queue");  // shows the values of the waiting nodes
        Deque<TracedNode> waiting = new ArrayDeque<>();  // the waiting nodes themselves, in the same order
        waiting.add(root);
        queue.push(root.peek());
        root.mark("frontier");
        while (!waiting.isEmpty()) {
            TracedNode node = waiting.remove();
            queue.pop();
            visit(node);
            for (TracedNode child : new TracedNode[] {node.left(), node.right()}) {
                if (child != null) {
                    waiting.add(child);
                    queue.push(child.peek());
                    child.mark("frontier");
                }
            }
        }
    }

    /** Run one traversal by name and return the values in the order they were visited. */
    public int[] traverse(String name) {
        switch (name) {
            case "preorder" -> {
                t.note("Pre-order: visit the node, then its left subtree, then its right subtree");
                preorder(root);
            }
            case "inorder" -> {
                t.note("In-order: visit the left subtree, then the node, then its right subtree");
                inorder(root);
            }
            case "postorder" -> {
                t.note("Post-order: visit the left subtree, then the right subtree, then the node");
                postorder(root);
            }
            case "levelorder" -> {
                t.note("Level order: visit the nodes in the order they join the queue");
                levelorder();
            }
            default -> throw new IllegalArgumentException("unknown traversal: " + name);
        }
        return order.toArray();
    }

    public static void run(Json input, Tracer t) {
        BinaryTreeTraversals tree = new BinaryTreeTraversals(t, input.get("tree"));
        tree.traverse(input.get("traversal").asString());
    }
}
