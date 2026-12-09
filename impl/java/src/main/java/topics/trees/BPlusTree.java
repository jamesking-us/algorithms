// A B+ tree: every key lives in a leaf, the nodes above only steer, and the leaves are linked in order.
package topics.trees;

import algoviz.Json;
import algoviz.TracedList;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Keys in a B+ tree of a given order: the most children an internal node may have.
 *
 * <p>A leaf holds at most {@code order - 1} keys and a link to the next leaf on its right. An
 * internal node holds at most {@code order - 1} separators and one more child than separators:
 * child {@code i} holds the keys from separator {@code i - 1} up to, but not including,
 * separator {@code i}. Every key is in a leaf, and every leaf is at the same depth.
 */
public final class BPlusTree {
    private final Tracer t;
    private final int order;
    private final TracedNodes nodes;
    private final List<TracedNode> scanned = new ArrayList<>();  // leaves still marked by the last range scan
    private TracedNode root;

    public BPlusTree(Tracer t, int order) {
        this.t = t;
        this.order = order;
        nodes = t.nodes("tree", "tree");
    }

    public TracedNode root() {
        return root;
    }

    /** The child of an internal node to follow for {@code key}: one past the last separator that is not greater. */
    private static int childFor(TracedNode node, int key) {
        int i = 0;
        while (i < node.keyCount() && key >= node.key(i)) {
            i++;
        }
        return i;
    }

    /** The position in a leaf of the first key that is not less than {@code key}. */
    private static int position(TracedNode leaf, int key) {
        int i = 0;
        while (i < leaf.keyCount() && leaf.key(i) < key) {
            i++;
        }
        return i;
    }

    /** Is the key in the tree? The search always goes down to a leaf. */
    public boolean contains(int key) {
        clearScan();
        if (root == null) {
            return false;
        }
        TracedNode node = root;
        nodes.pointer("cur", node);
        while (node.childCount() > 0) {
            int i = childFor(node, key);
            if (i > 0 && node.peekKey(i - 1) == key) {
                t.note(key + " is here only as a signpost: if the key is stored, it is in a leaf below, to the right");
            }
            node = node.childAt(i);
            nodes.pointer("cur", node);
        }
        int i = position(node, key);
        boolean found = i < node.keyCount() && node.peekKey(i) == key;
        nodes.drop("cur");
        return found;
    }

    /** Add a key to the leaf where it belongs, then split any node left too full. False if it was there. */
    public boolean insert(int key) {
        clearScan();
        if (root == null) {
            root = nodes.createKeys(List.of(key));
            nodes.pointer("root", root);
            return true;
        }
        // Walk down to a leaf, remembering each node passed and the child taken from it.
        List<TracedNode> path = new ArrayList<>();
        List<Integer> slots = new ArrayList<>();
        TracedNode node = root;
        nodes.pointer("cur", node);
        while (node.childCount() > 0) {
            int slot = childFor(node, key);
            path.add(node);
            slots.add(slot);
            node = node.childAt(slot);
            nodes.pointer("cur", node);
        }
        int i = position(node, key);
        if (i < node.keyCount() && node.peekKey(i) == key) {
            nodes.drop("cur");
            return false;
        }
        List<Integer> keys = node.keys();
        keys.add(i, key);
        node.setKeys(keys);
        nodes.drop("cur");

        // A node with `order` keys has one too many. Splitting it adds a separator to the node above.
        if (node.keyCount() == order) {
            node = splitLeaf(node, path, slots);
            while (node.keyCount() == order) {
                node = splitInternal(node, path, slots);
            }
        }
        return true;
    }

    /** Move the upper half of a leaf to a new leaf and COPY its first key up. Returns the node above. */
    private TracedNode splitLeaf(TracedNode leaf, List<TracedNode> path, List<Integer> slots) {
        List<Integer> keys = leaf.keys();
        int middle = order / 2;
        t.note(order + " keys are one too many for a leaf: " + keys.get(middle)
            + " and the keys after it move to a new leaf, and a copy of " + keys.get(middle) + " goes up as the separator");
        TracedNode right = nodes.createKeys(keys.subList(middle, keys.size()));
        TracedNode above = addAbove(leaf, keys.get(middle), right, path, slots);
        if (leaf.next() != null) {
            right.setNext(leaf.next());
        }
        leaf.setNext(right);  // the new leaf takes its place in the chain
        leaf.setKeys(keys.subList(0, middle));
        return above;
    }

    /** MOVE the middle separator of an internal node up and those after it to a new node. Returns the node above. */
    private TracedNode splitInternal(TracedNode node, List<TracedNode> path, List<Integer> slots) {
        List<Integer> keys = node.keys();
        List<TracedNode> children = node.children();
        int middle = order / 2;
        t.note(order + " separators are one too many: " + keys.get(middle)
            + " moves up, and the separators after it move to a new node");
        TracedNode right = nodes.createKeys(keys.subList(middle + 1, keys.size()));
        TracedNode above = addAbove(node, keys.get(middle), right, path, slots);
        right.setChildren(children.subList(middle + 1, children.size()));
        node.setChildren(children.subList(0, middle + 1));
        node.setKeys(keys.subList(0, middle));
        return above;
    }

    /** Put the separator and the new node {@code right} into the parent of {@code node}, just after it. Returns the parent. */
    private TracedNode addAbove(TracedNode node, int separator, TracedNode right, List<TracedNode> path,
            List<Integer> slots) {
        if (path.isEmpty()) {
            // The root itself was split: the tree grows a level, at the top.
            TracedNode above = nodes.createKeys(List.of(separator));
            above.setChildren(List.of(node, right));
            root = above;
            nodes.pointer("root", root);
            return above;
        }
        TracedNode above = path.remove(path.size() - 1);
        int slot = slots.remove(slots.size() - 1);
        List<Integer> aboveKeys = above.keys();
        aboveKeys.add(slot, separator);
        above.setKeys(aboveKeys);
        List<TracedNode> aboveChildren = above.children();
        aboveChildren.add(slot + 1, right);
        above.setChildren(aboveChildren);
        return above;
    }

    /** Append every key from {@code low} to {@code high} inclusive to {@code found}, in increasing order. */
    public void rangeScan(int low, int high, TracedList found) {
        clearScan();
        if (root == null) {
            return;
        }
        t.note("Keys from " + low + " to " + high + ": walk down once, to the leaf where " + low + " would be");
        TracedNode leaf = root;
        nodes.pointer("cur", leaf);
        while (leaf.childCount() > 0) {
            leaf = leaf.childAt(childFor(leaf, low));
            nodes.pointer("cur", leaf);
        }
        t.note("Now read along the leaves, following their links, until a key is greater than " + high);
        boolean past = false;
        while (true) {
            int i = 0;
            while (i < leaf.keyCount() && !past) {
                int key = leaf.key(i);
                if (key > high) {
                    past = true;
                } else if (key >= low) {
                    found.append(key);
                }
                i++;
            }
            leaf.mark("visited");
            scanned.add(leaf);
            if (past || leaf.next() == null) {
                break;
            }
            leaf = leaf.next();
            nodes.pointer("cur", leaf);
        }
        nodes.drop("cur");
    }

    /** Remove the marks the last range scan left on the leaves it read. */
    private void clearScan() {
        for (TracedNode leaf : scanned) {
            leaf.mark("idle");
        }
        scanned.clear();
    }

    /** The leftmost leaf, untraced. */
    public TracedNode firstLeaf() {
        TracedNode node = root;
        while (node != null && node.childCount() > 0) {
            node = node.childAt(0);
        }
        return node;
    }

    /** The keys in increasing order, read along the chain of leaves, untraced. */
    public List<Integer> toList() {
        List<Integer> keys = new ArrayList<>();
        for (TracedNode leaf = firstLeaf(); leaf != null; leaf = leaf.next()) {
            keys.addAll(leaf.keys());
        }
        return keys;
    }

    public static void run(Json input, Tracer t) {
        int order = input.get("order").asInt();
        BPlusTree tree = new BPlusTree(t, order);
        t.set("order", order);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int first = operation.get(1).asInt();
            switch (name) {
                case "insert" -> tree.insert(first);
                case "contains" -> tree.contains(first);
                case "range" -> {
                    int last = operation.get(2).asInt();
                    TracedList found = t.list("keys " + first + ".." + last);
                    tree.rangeScan(first, last, found);
                }
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
