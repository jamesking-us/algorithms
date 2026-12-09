// A Fenwick tree (binary indexed tree): prefix sums and point updates in O(log n), in one plain array.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * Prefix sums over values[1..n], with point updates. Index 0 is not used.
 *
 * <p>tree[i] holds the sum of a block of values that ends at i. The block is as long as the
 * lowest set bit of i is worth, {@code i & -i}: tree[6] covers values[5..6], tree[8] covers values[1..8].
 */
public final class FenwickTree {
    private final Tracer t;
    private final int n;
    private final int digits; // binary digits needed to write any index
    private final TracedArray values;
    private final TracedArray tree;
    private final List<Integer> marked = new ArrayList<>(); // tree cells the last operation marked
    private boolean queryShown = false;

    public FenwickTree(Tracer t, int[] values) {
        this.t = t;
        n = values.length;
        digits = Math.max(1, Integer.toBinaryString(n).length());
        int[] oneBased = new int[n + 1];
        System.arraycopy(values, 0, oneBased, 1, n);
        this.values = t.array("values", oneBased);
        tree = t.array("tree", new int[n + 1]);
        this.values.mark(0, "rejected");
        tree.mark(0, "rejected");
        build();
    }

    /** Start every cell with its own value, then add each finished cell into the next cell that covers it. */
    private void build() {
        t.note("Build: every cell starts with its own value");
        for (int i = 1; i <= n; i++) {
            tree.set(i, values.get(i));
        }
        t.note("Then each cell, in order, is added into the next longer block that contains it");
        for (int i = 1; i <= n; i++) {
            showBlock(i);
            int parent = i + (i & -i);
            if (parent <= n) {
                int blockSum = tree.get(i);
                tree.set(parent, tree.get(parent) + blockSum);
            }
        }
    }

    /** The sum of values[1..i]. */
    public int prefixSum(int i) {
        clearMarks();
        values.range("query", 1, i);
        queryShown = true;
        int total = prefix(i, "path");
        t.set("sum", total);
        return total;
    }

    /** The sum of values[lo..hi]: the prefix sum up to hi, less the prefix sum up to lo - 1. */
    public int rangeSum(int lo, int hi) {
        clearMarks();
        values.range("query", lo, hi);
        queryShown = true;
        int upper = prefix(hi, "path");
        int lower = prefix(lo - 1, "rejected");
        t.set("sum", upper + " - " + lower + " = " + (upper - lower));
        return upper - lower;
    }

    /** Add up the blocks that tile values[1..i], from the one ending at i back to the start. */
    private int prefix(int i, String state) {
        int total = 0;
        while (i > 0) {
            showBlock(i);
            total += tree.get(i);
            mark(i, state);
            i -= i & -i; // drop the lowest set bit: the block that ends where this one begins
        }
        return total;
    }

    /** Add delta to values[i], and to every tree cell whose block contains i. */
    public void add(int i, int delta) {
        clearMarks();
        if (queryShown) {
            values.range("query", 0, -1);
            queryShown = false;
        }
        values.set(i, values.get(i) + delta);
        while (i <= n) {
            showBlock(i);
            tree.set(i, tree.get(i) + delta);
            mark(i, "active");
            i += i & -i; // add the lowest set bit: the next longer block that contains this one
        }
    }

    /** Show i in binary and the block of values that tree[i] covers. */
    private void showBlock(int i) {
        int low = i & -i;
        t.set("i", i + " (binary " + binary(i, digits) + "), lowest set bit " + low);
        values.range("block", i - low + 1, i);
    }

    private void mark(int i, String state) {
        tree.mark(i, state);
        marked.add(i);
    }

    /** Remove the marks the previous operation left on the tree. */
    private void clearMarks() {
        for (int i : marked) {
            tree.mark(i, "idle");
        }
        marked.clear();
    }

    /** The values, without the unused slot 0, untraced. */
    public int[] toArray() {
        int[] all = values.toArray();
        return Arrays.copyOfRange(all, 1, all.length);
    }

    /** i written in binary, with leading zeros up to `digits` digits. */
    public static String binary(int i, int digits) {
        String text = Integer.toBinaryString(i);
        return "0".repeat(Math.max(0, digits - text.length())) + text;
    }

    private static void apply(FenwickTree tree, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "prefix_sum" -> tree.prefixSum(operation.get(1).asInt());
            case "range_sum" -> tree.rangeSum(operation.get(1).asInt(), operation.get(2).asInt());
            case "add" -> tree.add(operation.get(1).asInt(), operation.get(2).asInt());
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        FenwickTree tree = new FenwickTree(t, input.get("values").asIntArray());
        for (Json operation : input.get("operations").asList()) {
            apply(tree, operation);
        }
    }
}
