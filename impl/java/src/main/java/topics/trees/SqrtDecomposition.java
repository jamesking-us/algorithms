// Square-root decomposition: cut an array into blocks of about sqrt(n) values and keep each block's sum, so that a range sum reads O(sqrt n) numbers.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Range sums with point updates over blocks of `size` values.
 *
 * <p>Block k covers values[k * size .. (k + 1) * size - 1] (the last block may be shorter) and
 * blocks[k] is their sum. `size` is the smallest number whose square is at least n.
 */
public final class SqrtDecomposition {
    private final Tracer t;
    private final int n;
    private final int size;
    private final int count;
    private final TracedArray values;
    private final TracedArray blocks;
    private final List<Integer> marked = new ArrayList<>(); // blocks the last operation marked

    public SqrtDecomposition(Tracer t, int[] values) {
        this.t = t;
        n = values.length;
        int s = 1;
        while (s * s < n) {
            s++;
        }
        size = s;
        count = (n + size - 1) / size;
        this.values = t.array("values", values);
        blocks = t.array("blocks", new int[count]);
        t.set("block size", size);
        build();
    }

    /** Each block's sum, one block at a time. */
    private void build() {
        t.note("Cut " + n + " values into blocks of " + size + ", and add up each block");
        for (int k = 0; k < count; k++) {
            int lo = blockLo(k);
            int hi = blockHi(k);
            values.range("block", lo, hi);
            int total = 0;
            for (int i = lo; i <= hi; i++) {
                total += values.get(i);
            }
            blocks.set(k, total);
        }
        values.range("block", 0, -1);
    }

    /** The first position of block k. */
    private int blockLo(int k) {
        return k * size;
    }

    /** The last position of block k. */
    private int blockHi(int k) {
        return Math.min((k + 1) * size, n) - 1;
    }

    /** The sum of values[lo..hi], both ends included. */
    public int rangeSum(int lo, int hi) {
        clearMarks();
        values.range("query", lo, hi);
        int first = lo / size;
        int last = hi / size;
        int total = 0;
        if (first == last) {
            t.note("Both ends are in one block: add up the values one by one");
            total += addValues(first, lo, hi);
        } else {
            total += addValues(first, lo, blockHi(first));
            for (int k = first + 1; k < last; k++) {
                mark(k, "path"); // a whole block inside the query: its sum is used as it is
                values.range("block", blockLo(k), blockHi(k));
                total += blocks.get(k);
            }
            total += addValues(last, blockLo(last), hi);
        }
        values.range("block", 0, -1);
        t.set("sum", total);
        return total;
    }

    /** Part of block k is in the query: add up just those values. */
    private int addValues(int k, int lo, int hi) {
        mark(k, "active");
        values.range("block", lo, hi);
        int total = 0;
        for (int i = lo; i <= hi; i++) {
            total += values.get(i);
        }
        return total;
    }

    /** Set values[index]: its block's sum changes by the difference. */
    public void update(int index, int value) {
        clearMarks();
        values.range("query", 0, -1);
        int old = values.get(index);
        values.set(index, value);
        int k = index / size;
        mark(k, "active");
        int blockSum = blocks.get(k);
        blocks.set(k, blockSum + value - old);
    }

    private void mark(int k, String state) {
        blocks.mark(k, state);
        marked.add(k);
    }

    private void clearMarks() {
        for (int k : marked) {
            blocks.mark(k, "idle");
        }
        marked.clear();
    }

    /** The values, untraced. */
    public int[] toArray() {
        return values.toArray();
    }

    private static void apply(SqrtDecomposition blocks, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "range_sum" -> blocks.rangeSum(operation.get(1).asInt(), operation.get(2).asInt());
            case "update" -> blocks.update(operation.get(1).asInt(), operation.get(2).asInt());
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        SqrtDecomposition blocks = new SqrtDecomposition(t, input.get("values").asIntArray());
        for (Json operation : input.get("operations").asList()) {
            apply(blocks, operation);
        }
    }
}
