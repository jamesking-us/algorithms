// A 2-3 tree: a search tree of 2-nodes and 3-nodes whose leaves are all at the same depth.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Keys in a 2-3 tree.
 *
 * <p>A 2-node holds one key and, unless it is a leaf, two children; a 3-node holds two keys and three
 * children. Child i holds the keys between key i - 1 and key i. A new key goes into a leaf. A leaf
 * that then holds three keys is a 4-node, which is not allowed: it splits into two 2-nodes and pushes
 * its middle key up into its parent, which may split in turn. Only a split of the root makes the tree
 * taller, by one level at the top.
 */
public final class TwoThreeTree {
    private final Tracer t;
    private final TracedNodes nodes;
    private TracedNode root;
    private int height;

    public TwoThreeTree(Tracer t) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
    }

    /** The position in {@code node} of the first key that is not less than {@code key}: which child to follow. */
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

    /** Add a key to the leaf where its search ends, then split any 4-node on the way back up. False if it was there. */
    public boolean insert(int key) {
        if (root == null) {
            root = nodes.createKeys(List.of(key));
            nodes.pointer("root", root);
            grow();
            return true;
        }
        // Walk down to a leaf, remembering the nodes passed.
        List<TracedNode> path = new ArrayList<>();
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
            node = node.childAt(i);
        }
        List<Integer> keys = node.keys();
        keys.add(i, key);
        node.setKeys(keys);
        nodes.drop("cur");

        while (node.keyCount() == 3) {
            node = split(node, path);
        }
        return true;
    }

    /** Split the 4-node {@code node} into two 2-nodes and push its middle key up. Returns the node above. */
    private TracedNode split(TracedNode node, List<TracedNode> path) {
        int small = node.peekKey(0);
        int middle = node.peekKey(1);
        int large = node.peekKey(2);
        List<TracedNode> children = node.children();
        t.note("[" + small + ", " + middle + ", " + large + "] is a 4-node: push " + middle + " up, keep " + small
                + " and " + large + " as two 2-nodes");
        TracedNode right = nodes.createKeys(List.of(large));
        TracedNode above;
        if (path.isEmpty()) {
            // The root itself split: a new root above it, and every leaf is one level deeper.
            above = nodes.createKeys(List.of(middle));
            above.setChildren(List.of(node, right));
            root = above;
            nodes.pointer("root", root);
            grow();
        } else {
            above = path.remove(path.size() - 1);
            List<TracedNode> aboveChildren = above.children();
            int slot = aboveChildren.indexOf(node);
            List<Integer> aboveKeys = above.keys();
            aboveKeys.add(slot, middle);
            above.setKeys(aboveKeys);
            aboveChildren.add(slot + 1, right);
            above.setChildren(aboveChildren);
        }
        if (!children.isEmpty()) {
            right.setChildren(List.of(children.get(2), children.get(3)));
            node.setChildren(List.of(children.get(0), children.get(1)));
        }
        node.setKeys(List.of(small));
        return above;
    }

    private void grow() {
        height++;
        t.set("height", height);
    }

    public static void run(Json input, Tracer t) {
        TwoThreeTree tree = new TwoThreeTree(t);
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
