// A B-tree: a search tree whose nodes hold several keys, kept shallow by splitting full nodes.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Keys in a B-tree of a given order: the most children a node may have.
 *
 * <p>A node holds at most {@code order - 1} keys in increasing order. A node that is not a leaf
 * has one more child than it has keys: child {@code i} holds the keys that lie between key
 * {@code i - 1} and key {@code i}. Every leaf is at the same depth.
 */
public final class BTree {
    private final Tracer t;
    private final int order;
    private final TracedNodes nodes;
    private TracedNode root;

    public BTree(Tracer t, int order) {
        this.t = t;
        this.order = order;
        nodes = t.nodes("tree", "tree");
    }

    public TracedNode root() {
        return root;
    }

    /** The position in {@code node} of the first key that is not less than {@code key}. */
    private static int find(TracedNode node, int key) {
        int i = 0;
        while (i < node.keyCount() && node.key(i) < key) {
            i++;
        }
        return i;
    }

    /** Is the key in the tree? One node on each level is read. */
    public boolean contains(int key) {
        TracedNode node = root;
        boolean found = false;
        while (node != null && !found) {
            nodes.pointer("cur", node);
            int i = find(node, key);
            if (i < node.keyCount() && node.peekKey(i) == key) {
                found = true;
            } else if (node.childCount() == 0) {
                node = null;
            } else {
                node = node.childAt(i);
            }
        }
        nodes.drop("cur");
        return found;
    }

    /** Add a key to the leaf where it belongs, then split any node left too full. False if it was there. */
    public boolean insert(int key) {
        if (root == null) {
            root = nodes.createKeys(List.of(key));
            nodes.pointer("root", root);
            return true;
        }
        // Walk down to a leaf, remembering each node passed and the child taken from it.
        List<TracedNode> path = new ArrayList<>();
        List<Integer> slots = new ArrayList<>();
        TracedNode node = root;
        int i;
        while (true) {
            nodes.pointer("cur", node);
            i = find(node, key);
            if (i < node.keyCount() && node.peekKey(i) == key) {
                nodes.drop("cur");
                return false;
            }
            if (node.childCount() == 0) {
                break;
            }
            path.add(node);
            slots.add(i);
            node = node.childAt(i);
        }
        List<Integer> keys = node.keys();
        keys.add(i, key);
        node.setKeys(keys);
        nodes.drop("cur");

        // A node with `order` keys has one too many: split it, which may fill the node above.
        while (node.keyCount() == order) {
            node = split(node, path, slots);
        }
        return true;
    }

    /** Move the middle key of {@code node} up and the keys after it to a new node. Returns the node above. */
    private TracedNode split(TracedNode node, List<TracedNode> path, List<Integer> slots) {
        List<Integer> keys = node.keys();
        List<TracedNode> children = node.children();
        int middle = (order - 1) / 2;
        t.note(order + " keys are one too many: move " + keys.get(middle) + " up and split the rest around it");
        TracedNode right = nodes.createKeys(keys.subList(middle + 1, keys.size()));
        TracedNode above;
        if (path.isEmpty()) {
            // The root itself was split: the tree grows a level, at the top.
            above = nodes.createKeys(List.of(keys.get(middle)));
            above.setChildren(List.of(node, right));
            root = above;
            nodes.pointer("root", root);
        } else {
            above = path.remove(path.size() - 1);
            int slot = slots.remove(slots.size() - 1);
            List<Integer> aboveKeys = above.keys();
            aboveKeys.add(slot, keys.get(middle));
            above.setKeys(aboveKeys);
            List<TracedNode> aboveChildren = above.children();
            aboveChildren.add(slot + 1, right);
            above.setChildren(aboveChildren);
        }
        if (!children.isEmpty()) {
            right.setChildren(children.subList(middle + 1, children.size()));
            node.setChildren(children.subList(0, middle + 1));
        }
        node.setKeys(keys.subList(0, middle));
        return above;
    }

    public static void run(Json input, Tracer t) {
        int order = input.get("order").asInt();
        BTree tree = new BTree(t, order);
        t.set("order", order);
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
