// Tree sort: insert every value into a binary search tree, then read the tree back in order.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;

public final class TreeSort {
    private TreeSort() {}

    public static void sort(TracedArray a, Tracer t) {
        TracedNodes nodes = t.nodes("tree", "tree");
        t.note("Insert each value into a binary search tree: smaller to the left, equal or larger to the right");
        TracedNode root = null;
        for (int i = 0; i < a.size(); i++) {
            a.pointer("next", i);
            int value = a.get(i);
            root = insert(nodes, root, value);
            a.mark(i, "visited");
        }
        a.pointer("next", -1);
        t.note("Walk the tree in order (left subtree, node, right subtree) and write each value back");
        writeInOrder(a, nodes, root, 0);
        if (root != null) {
            nodes.drop("cur");
        }
    }

    /** Add value below root, as a new leaf. Equal values go right, so the sort is stable. Returns the root. */
    private static TracedNode insert(TracedNodes nodes, TracedNode root, int value) {
        if (root == null) {
            root = nodes.create(value);
            nodes.pointer("root", root);
            return root;
        }
        TracedNode cur = root;
        while (true) {
            nodes.pointer("cur", cur);
            if (value < cur.value()) {
                if (cur.left() == null) {
                    cur.setLeft(nodes.create(value));
                    break;
                }
                cur = cur.left();
            } else {
                if (cur.right() == null) {
                    cur.setRight(nodes.create(value));
                    break;
                }
                cur = cur.right();
            }
        }
        nodes.drop("cur");
        return root;
    }

    /** Write the subtree's values into a from position k, smallest first. Returns the next free position. */
    private static int writeInOrder(TracedArray a, TracedNodes nodes, TracedNode node, int k) {
        if (node == null) {
            return k;
        }
        k = writeInOrder(a, nodes, node.left(), k);
        nodes.pointer("cur", node);
        int value = node.value();
        a.set(k, value);
        a.mark(k, "done");
        node.mark("done");
        return writeInOrder(a, nodes, node.right(), k + 1);
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t);
    }
}
