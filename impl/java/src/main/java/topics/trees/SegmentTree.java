// A segment tree: the sums of a hierarchy of ranges, so that any range can be summed, or a value changed, in O(log n).
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Range sums over an array of integers, with point updates.
 *
 * <p>The tree is stored in an array: the root is tree[0] and the children of tree[i] are
 * tree[2i+1] and tree[2i+2]. The last `leaves` cells are the leaves, and leaf k is values[k].
 */
public final class SegmentTree {
    private final Tracer t;
    private final int n;
    private final int leaves;
    private final TracedArray tree;
    private final TracedArray values;
    private final List<Integer> marked = new ArrayList<>(); // tree nodes the last operation marked
    private boolean queryShown = false;

    public SegmentTree(Tracer t, int[] values) {
        this.t = t;
        n = values.length;
        int size = 1;
        while (size < n) {
            size *= 2; // a power of two, so that all the leaves are on the bottom level
        }
        leaves = size;
        tree = t.array("tree", new int[2 * leaves - 1], "heap");
        this.values = t.array("values", values);
        build();
    }

    /** Copy the values into the leaves, then give every parent the sum of its two children. */
    private void build() {
        t.note("Build: copy the values into the leaves");
        int firstLeaf = leaves - 1;
        for (int k = 0; k < n; k++) {
            tree.set(firstLeaf + k, values.get(k));
        }
        t.note("Then every parent, from the last one back to the root, gets the sum of its two children");
        for (int node = firstLeaf - 1; node >= 0; node--) {
            int left = tree.get(2 * node + 1);
            int right = tree.get(2 * node + 2);
            tree.set(node, left + right);
        }
    }

    /** The sum of values[lo..hi], both ends included. */
    public int rangeSum(int lo, int hi) {
        clearMarks();
        values.range("query", lo, hi);
        queryShown = true;
        int total = sum(0, 0, leaves - 1, lo, hi);
        t.set("sum", total);
        return total;
    }

    /** The sum of the part of values[lo..hi] that lies under a node. The node stands for values[nodeLo..nodeHi]. */
    private int sum(int node, int nodeLo, int nodeHi, int lo, int hi) {
        showSpan(nodeLo, nodeHi);
        if (hi < nodeLo || nodeHi < lo) {
            mark(node, "rejected"); // no overlap: nothing under this node is wanted
            return 0;
        }
        if (lo <= nodeLo && nodeHi <= hi) {
            mark(node, "path"); // entirely inside the query: its sum is used whole
            return tree.get(node);
        }
        mark(node, "active"); // partly inside: ask both children
        int mid = (nodeLo + nodeHi) / 2;
        int left = sum(2 * node + 1, nodeLo, mid, lo, hi);
        int right = sum(2 * node + 2, mid + 1, nodeHi, lo, hi);
        return left + right;
    }

    /** Set values[index] and repair the sums on the path from its leaf up to the root. */
    public void update(int index, int value) {
        clearMarks();
        if (queryShown) {
            values.range("query", 0, -1);
            queryShown = false;
        }
        values.set(index, value);
        int node = leaves - 1 + index;
        int width = 1; // how many values the node stands for
        showSpan(index, index);
        mark(node, "active");
        tree.set(node, value);
        while (node > 0) {
            node = (node - 1) / 2;
            width *= 2;
            int nodeLo = index - index % width;
            showSpan(nodeLo, nodeLo + width - 1);
            mark(node, "active");
            int left = tree.get(2 * node + 1);
            int right = tree.get(2 * node + 2);
            tree.set(node, left + right);
        }
    }

    /** Show which of the values a tree node stands for. */
    private void showSpan(int nodeLo, int nodeHi) {
        values.range("node", nodeLo, Math.min(nodeHi, n - 1));
    }

    private void mark(int node, String state) {
        tree.mark(node, state);
        marked.add(node);
    }

    /** Remove the marks the previous operation left on the tree. */
    private void clearMarks() {
        for (int node : marked) {
            tree.mark(node, "idle");
        }
        marked.clear();
    }

    /** The values, untraced. */
    public int[] toArray() {
        return values.toArray();
    }

    private static void apply(SegmentTree tree, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "range_sum" -> tree.rangeSum(operation.get(1).asInt(), operation.get(2).asInt());
            case "update" -> tree.update(operation.get(1).asInt(), operation.get(2).asInt());
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        SegmentTree tree = new SegmentTree(t, input.get("values").asIntArray());
        for (Json operation : input.get("operations").asList()) {
            apply(tree, operation);
        }
    }
}
