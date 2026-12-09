// A pairing heap: a min-heap as one multiway tree, tidied up by pairing the root's children when the root is removed.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * A min-heap of distinct integers as one heap-ordered tree in which a node may have any number of
 * children.
 *
 * <p>Two trees meld in one comparison: the root with the larger key becomes the first child of the
 * other. Insert and decrease-key are a meld each. Delete-min removes the root and must meld its
 * children back into one tree, which it does in two passes: meld them in pairs from left to right,
 * then meld the results from right to left. The tree hangs under the head H; while the root is being
 * replaced, the trees waiting to be melded hang there side by side.
 */
public final class PairingHeap {
    private final Tracer t;
    private final TracedNodes nodes;
    private final TracedNode head;
    private TracedNode root;
    private final Map<Integer, TracedNode> parent = new HashMap<>(); // by node number
    private final Map<Integer, TracedNode> byKey = new HashMap<>(); // to find the node an operation names
    private int size;

    public PairingHeap(Tracer t, TracedNodes nodes) {
        this.t = t;
        this.nodes = nodes;
        this.head = nodes.create(0, "H");
    }

    /** Two trees become one: the root with the larger key becomes the first child of the other. */
    private TracedNode meld(TracedNode a, TracedNode b) {
        int aKey = a.value();
        int bKey = b.value();
        if (bKey < aKey) {
            TracedNode smaller = b;
            b = a;
            a = smaller;
        }
        List<TracedNode> children = new ArrayList<>(List.of(b));
        children.addAll(a.children());
        a.setChildren(children);
        parent.put(b.id(), a);
        return a;
    }

    private void setRoot(TracedNode root) {
        this.root = root;
        head.setChildren(root == null ? List.of() : List.of(root));
        nodes.pointer("root", root);
    }

    /** A new key is a tree of one node: meld it with the root. */
    public void insert(int key) {
        TracedNode node = nodes.create(key);
        parent.put(node.id(), null);
        byKey.put(key, node);
        if (root == null) {
            setRoot(node);
        } else {
            head.setChildren(List.of(root, node));
            setRoot(meld(root, node));
        }
        size++;
        t.set("size", size);
    }

    /** Lower a key. Unless the node is the root, cut it out with its subtree and meld that with the root. */
    public void decreaseKey(int key, int smaller) {
        TracedNode x = byKey.remove(key);
        byKey.put(smaller, x);
        x.setValue(smaller);
        TracedNode p = parent.get(x.id());
        if (p == null) {
            return; // the root only gets smaller: the order holds
        }
        t.note("Cut " + smaller + " from its parent " + p.peek() + " and meld it with the root");
        List<TracedNode> siblings = p.children();
        siblings.remove(x);
        p.setChildren(siblings);
        parent.put(x.id(), null);
        head.setChildren(List.of(root, x));
        setRoot(meld(root, x));
    }

    /** Remove the root, then meld its children back into one tree in two passes. */
    public Integer extractMin() {
        if (root == null) {
            t.note("The heap is empty: nothing to extract");
            return null;
        }
        TracedNode top = root;
        int key = top.peek();
        t.set("extracted", key);
        byKey.remove(key);
        List<TracedNode> trees = top.children();
        top.setChildren(List.of());
        head.setChildren(trees);
        nodes.free(top);
        for (TracedNode tree : trees) {
            parent.put(tree.id(), null);
        }
        size--;
        t.set("size", size);
        if (trees.size() <= 1) {
            setRoot(trees.isEmpty() ? null : trees.get(0)); // nothing to pair
            return key;
        }

        // First pass, left to right: meld the first two trees, then the next two, and so on.
        t.note("First pass: meld the " + trees.size() + " subtrees in pairs, from left to right");
        List<TracedNode> paired = new ArrayList<>();
        int i = 0;
        while (i + 1 < trees.size()) {
            nodes.pointer("a", trees.get(i));
            nodes.pointer("b", trees.get(i + 1));
            paired.add(meld(trees.get(i), trees.get(i + 1)));
            List<TracedNode> waiting = new ArrayList<>(paired);
            waiting.addAll(trees.subList(i + 2, trees.size()));
            head.setChildren(waiting);
            i += 2;
        }
        if (i < trees.size()) {
            paired.add(trees.get(i)); // an odd one out waits for the second pass
        }
        nodes.drop("a");
        nodes.drop("b");

        // Second pass, right to left: meld each tree into the one built from those after it.
        t.note("Second pass: meld the " + paired.size() + " trees into one, from right to left");
        TracedNode whole = paired.remove(paired.size() - 1);
        while (!paired.isEmpty()) {
            nodes.pointer("a", paired.get(paired.size() - 1));
            nodes.pointer("b", whole);
            TracedNode next = paired.remove(paired.size() - 1);
            whole = meld(next, whole);
            List<TracedNode> waiting = new ArrayList<>(paired);
            waiting.add(whole);
            head.setChildren(waiting);
        }
        nodes.drop("a");
        nodes.drop("b");
        setRoot(whole);
        return key;
    }

    public static void run(Json input, Tracer t) {
        TracedNodes nodes = t.nodes("heap", "tree");
        PairingHeap heap = new PairingHeap(t, nodes);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            if (name.equals("insert")) {
                heap.insert(operation.get(1).asInt());
            } else if (name.equals("extract_min")) {
                heap.extractMin();
            } else if (name.equals("decrease")) {
                heap.decreaseKey(operation.get(1).asInt(), operation.get(2).asInt());
            }
        }
    }
}
