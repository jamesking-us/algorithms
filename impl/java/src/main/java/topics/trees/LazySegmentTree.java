// A segment tree with lazy propagation: add a number to every value in a range, or sum any range, in O(log n).
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Range sums over an array of integers, with range additions.
 *
 * <p>Each node stands for a stretch values[lo..hi] and holds its sum. A node above the leaves
 * may also hold a pending addition, its tag (shown beside it): an amount already added to
 * every value of the stretch, and so to the node's sum, but not yet to the sums below it.
 * Before anything goes below a tagged node, the tag is pushed down to its two children.
 */
public final class LazySegmentTree {
    private final Tracer t;
    private final int n;
    private final TracedArray values;
    private final TracedNodes nodes;
    private final List<Integer> pending = new ArrayList<>(); // the tag of each node, by node id
    private final List<TracedNode> marked = new ArrayList<>(); // nodes the last operation marked
    private final TracedNode root;

    public LazySegmentTree(Tracer t, int[] values) {
        this.t = t;
        n = values.length;
        this.values = t.array("values", values);
        nodes = t.nodes("tree", "tree");
        t.note("Build: each node gets the sum of its stretch, from its two children");
        root = build(0, n - 1);
        nodes.pointer("root", root);
        t.note("From here on, values keeps the starting values: additions are recorded only in the tree");
    }

    /** The subtree for values[lo..hi]. */
    private TracedNode build(int lo, int hi) {
        if (lo == hi) {
            return create(values.get(lo));
        }
        TracedNode node = create(0);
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

    /** Add delta to every one of values[lo..hi]. */
    public void rangeAdd(int lo, int hi, int delta) {
        start(lo, hi);
        t.note("Add " + delta + " to every value from " + lo + " to " + hi);
        add(root, 0, n - 1, lo, hi, delta);
    }

    private void add(TracedNode node, int nodeLo, int nodeHi, int lo, int hi, int delta) {
        showSpan(nodeLo, nodeHi);
        if (hi < nodeLo || nodeHi < lo) {
            mark(node, "rejected"); // no overlap: nothing here changes
            return;
        }
        if (lo <= nodeLo && nodeHi <= hi) {
            mark(node, "path"); // entirely inside: change the sum, leave a tag for the children, stop
            apply(node, nodeLo, nodeHi, delta);
            return;
        }
        mark(node, "active"); // partly inside: the children must be right before they are changed
        pushDown(node, nodeLo, nodeHi);
        int mid = (nodeLo + nodeHi) / 2;
        add(node.left(), nodeLo, mid, lo, hi, delta);
        add(node.right(), mid + 1, nodeHi, lo, hi, delta);
        int leftSum = node.left().value();
        int rightSum = node.right().value();
        node.setValue(leftSum + rightSum);
    }

    /** The sum of values[lo..hi], both ends included, with every addition so far. */
    public int rangeSum(int lo, int hi) {
        start(lo, hi);
        int total = sum(root, 0, n - 1, lo, hi);
        t.set("sum", total);
        return total;
    }

    private int sum(TracedNode node, int nodeLo, int nodeHi, int lo, int hi) {
        showSpan(nodeLo, nodeHi);
        if (hi < nodeLo || nodeHi < lo) {
            mark(node, "rejected");
            return 0;
        }
        if (lo <= nodeLo && nodeHi <= hi) {
            mark(node, "path"); // its sum already includes its own tag and every tag above it
            return node.value();
        }
        mark(node, "active");
        pushDown(node, nodeLo, nodeHi);
        int mid = (nodeLo + nodeHi) / 2;
        int left = sum(node.left(), nodeLo, mid, lo, hi);
        int right = sum(node.right(), mid + 1, nodeHi, lo, hi);
        return left + right;
    }

    /** Add delta to every value under the node: its sum grows by delta per value, and the children are owed delta. */
    private void apply(TracedNode node, int nodeLo, int nodeHi, int delta) {
        int old = node.value();
        node.setValue(old + delta * (nodeHi - nodeLo + 1));
        if (nodeLo < nodeHi) {
            setPending(node, pending.get(node.id()) + delta);
        }
    }

    /** Hand the node's tag to its two children, so that their sums are right. */
    private void pushDown(TracedNode node, int nodeLo, int nodeHi) {
        int tag = pending.get(node.id());
        if (tag == 0) {
            return;
        }
        t.note("Push the tag " + tagText(tag) + " down to both children before going below");
        int mid = (nodeLo + nodeHi) / 2;
        apply(node.left(), nodeLo, mid, tag);
        apply(node.right(), mid + 1, nodeHi, tag);
        setPending(node, 0);
    }

    private void setPending(TracedNode node, int tag) {
        pending.set(node.id(), tag);
        node.note(tagText(tag));
    }

    /** +3 or -2, or nothing for no tag. */
    private static String tagText(int tag) {
        if (tag == 0) {
            return "";
        }
        return tag > 0 ? "+" + tag : Integer.toString(tag);
    }

    private TracedNode create(int value) {
        pending.add(0);
        return nodes.create(value);
    }

    /** Clear the previous operation's marks and show the new range. */
    private void start(int lo, int hi) {
        for (TracedNode node : marked) {
            node.mark("idle");
        }
        marked.clear();
        values.range("query", lo, hi);
    }

    /** Show which of the values a tree node stands for. */
    private void showSpan(int nodeLo, int nodeHi) {
        values.range("node", nodeLo, nodeHi);
    }

    private void mark(TracedNode node, String state) {
        node.mark(state);
        marked.add(node);
    }

    public static void run(Json input, Tracer t) {
        LazySegmentTree tree = new LazySegmentTree(t, input.get("values").asIntArray());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int lo = operation.get(1).asInt();
            int hi = operation.get(2).asInt();
            switch (name) {
                case "add" -> tree.rangeAdd(lo, hi, operation.get(3).asInt());
                case "sum" -> tree.rangeSum(lo, hi);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
