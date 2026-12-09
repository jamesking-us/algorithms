// A persistent segment tree: each point update makes a new version by copying one path of nodes, and every old version can still be queried.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Range sums over every version of an array of integers.
 *
 * <p>A node stands for a stretch values[lo..hi] and holds its sum. Nodes are never changed
 * once they are finished. An update copies the nodes on the path from a version's root
 * down to the changed leaf, about log n of them; each copy links to one new child and
 * to one old child that the two versions share. A version is nothing but its root.
 */
public final class PersistentSegmentTree {
    private final Tracer t;
    private final int n;
    private final TracedArray values;
    private final TracedNodes nodes;
    private final List<TracedNode> roots = new ArrayList<>(); // the root of each version
    private final List<TracedNode> marked = new ArrayList<>(); // nodes the last operation marked

    public PersistentSegmentTree(Tracer t, int[] values) {
        this.t = t;
        n = values.length;
        this.values = t.array("values", values);
        nodes = t.nodes("tree", "tree");
        t.legend("frontier", "New copy");
        t.legend("tree", "Shared");
        t.note("Build version 0: each node gets the sum of its stretch, from its two children");
        addVersion(build(0, n - 1));
        t.note("The values show version 0. A new version writes nothing here: only new nodes");
    }

    /** The subtree for values[lo..hi]. */
    private TracedNode build(int lo, int hi) {
        if (lo == hi) {
            return nodes.create(values.get(lo));
        }
        TracedNode node = nodes.create(0);
        int mid = (lo + hi) / 2;
        TracedNode left = build(lo, mid);
        node.setLeft(left);
        TracedNode right = build(mid + 1, hi);
        node.setRight(right);
        int leftSum = left.value();
        int rightSum = right.value();
        node.setValue(leftSum + rightSum);
        return node;
    }

    /** A new version: {@code version} with values[index] set to {@code value}. Returns its number. */
    public int update(int version, int index, int value) {
        clearMarks();
        values.range("query", 0, -1);
        t.note("Version " + roots.size() + ": version " + version + " with position " + index + " set to " + value);
        TracedNode root = update(roots.get(version), 0, n - 1, index, value);
        addVersion(root);
        return roots.size() - 1;
    }

    /** A copy of the old subtree for values[lo..hi] with values[index] changed. Only the path is copied. */
    private TracedNode update(TracedNode old, int lo, int hi, int index, int value) {
        showSpan(lo, hi);
        if (lo == hi) {
            TracedNode leaf = nodes.create(value);
            mark(leaf, "frontier");
            return leaf;
        }
        TracedNode copy = nodes.create(old.value()); // the same sum for now, and soon the same children but one
        mark(copy, "frontier");
        int mid = (lo + hi) / 2;
        if (index <= mid) {
            TracedNode shared = old.right();
            copy.setRight(shared);
            mark(shared, "tree");
            TracedNode changed = update(old.left(), lo, mid, index, value);
            copy.setLeft(changed);
        } else {
            TracedNode shared = old.left();
            copy.setLeft(shared);
            mark(shared, "tree");
            TracedNode changed = update(old.right(), mid + 1, hi, index, value);
            copy.setRight(changed);
        }
        showSpan(lo, hi);
        int leftSum = copy.left().value();
        int rightSum = copy.right().value();
        copy.setValue(leftSum + rightSum);
        return copy;
    }

    /** The sum of values[lo..hi] in the given version, both ends included. */
    public int rangeSum(int version, int lo, int hi) {
        clearMarks();
        values.range("query", lo, hi);
        t.note("Sum positions " + lo + " to " + hi + " in version " + version + ", starting from its root");
        int total = sum(roots.get(version), 0, n - 1, lo, hi);
        t.set("sum", total);
        return total;
    }

    private int sum(TracedNode node, int nodeLo, int nodeHi, int lo, int hi) {
        showSpan(nodeLo, nodeHi);
        if (hi < nodeLo || nodeHi < lo) {
            mark(node, "rejected"); // no overlap
            return 0;
        }
        if (lo <= nodeLo && nodeHi <= hi) {
            mark(node, "path"); // entirely inside: its sum is used whole
            return node.value();
        }
        mark(node, "active");
        int mid = (nodeLo + nodeHi) / 2;
        int left = sum(node.left(), nodeLo, mid, lo, hi);
        int right = sum(node.right(), mid + 1, nodeHi, lo, hi);
        return left + right;
    }

    private void addVersion(TracedNode root) {
        nodes.pointer("v" + roots.size(), root);
        roots.add(root);
    }

    /** Show which of the positions a tree node stands for. */
    private void showSpan(int nodeLo, int nodeHi) {
        values.range("node", nodeLo, nodeHi);
    }

    private void mark(TracedNode node, String state) {
        node.mark(state);
        marked.add(node);
    }

    private void clearMarks() {
        for (TracedNode node : marked) {
            node.mark("idle");
        }
        marked.clear();
    }

    public static void run(Json input, Tracer t) {
        PersistentSegmentTree tree = new PersistentSegmentTree(t, input.get("values").asIntArray());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int a = operation.get(1).asInt();
            int b = operation.get(2).asInt();
            int c = operation.get(3).asInt();
            switch (name) {
                case "update" -> tree.update(a, b, c);
                case "sum" -> tree.rangeSum(a, b, c);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
