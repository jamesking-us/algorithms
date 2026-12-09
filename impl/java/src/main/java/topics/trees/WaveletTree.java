// A wavelet tree: one bit per value per level says which half of the alphabet the value is in, and counting bits answers rank and k-th smallest queries on any range in O(log sigma).
package topics.trees;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A wavelet tree over values in 0..sigma-1, sigma a power of two, stored level by level.
 *
 * <p>Level 0 is the sequence. A node splits its values by one bit, the most significant first: bit
 * 0 sends a value to the left child, bit 1 to the right, keeping their order. Laid out level by
 * level, every node is a contiguous stretch of its level, with the left child's values first. Row
 * "bits d" holds each value's bit at level d, and "ones d" counts the ones in "bits d" before each
 * position, so that the ones in any stretch take two reads.
 */
public final class WaveletTree {
    private final Tracer t;
    private final int n;
    private final int levels;
    private final TracedGrid table;
    private final List<int[]> marked = new ArrayList<>(); // cells the last query marked

    public WaveletTree(Tracer t, int sigma, int[] values) {
        this.t = t;
        n = values.length;
        int count = 0;
        while ((1 << count) < sigma) {
            count++;
        }
        levels = count;
        List<String> rows = new ArrayList<>();
        for (int d = 0; d < levels; d++) {
            rows.addAll(List.of("level " + d, "bits " + d, "ones " + d));
        }
        rows.add("level " + levels);
        List<String> cols = new ArrayList<>();
        for (int i = 0; i <= n; i++) {
            cols.add(String.valueOf(i));
        }
        table = t.table("levels", rows, cols);
        build(values);
    }

    /** 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st. */
    public static String ordinal(int k) {
        if (k % 100 >= 11 && k % 100 <= 13) {
            return k + "th";
        }
        return k + switch (k % 10) {
            case 1 -> "st";
            case 2 -> "nd";
            case 3 -> "rd";
            default -> "th";
        };
    }

    private static int level(int d) {
        return 3 * d;
    }

    private static int bits(int d) {
        return 3 * d + 1;
    }

    private static int ones(int d) {
        return 3 * d + 2;
    }

    private void build(int[] values) {
        t.note("Level 0 is the sequence itself");
        for (int i = 0; i < n; i++) {
            table.set(level(0), i, values[i]);
        }
        List<int[]> nodes = new ArrayList<>(List.of(new int[] {0, n}));
        for (int d = 0; d < levels; d++) {
            int shift = levels - 1 - d;
            t.note("Level " + d + ": bit " + shift + " of each value; 0 goes left, 1 goes right");
            table.set(ones(d), 0, 0);
            int count = 0;
            for (int i = 0; i < n; i++) {
                int value = table.get(level(d), i);
                int bit = (value >> shift) & 1;
                table.set(bits(d), i, bit);
                count += bit;
                table.set(ones(d), i + 1, count);
            }
            // Each node passes its 0s, then its 1s, to the next level, each group in its order.
            List<int[]> children = new ArrayList<>();
            for (int[] node : nodes) {
                int start = node[0];
                int end = node[1];
                int at = start;
                for (int want = 0; want <= 1; want++) {
                    int first = at;
                    for (int i = start; i < end; i++) {
                        if (table.value(bits(d), i) == want) {
                            table.set(level(d + 1), at, table.value(level(d), i));
                            at++;
                        }
                    }
                    children.add(new int[] {first, at});
                }
            }
            nodes = children;
        }
        t.note("Level " + levels + " holds the values in sorted order");
    }

    /** The k-th smallest (k from 1) of values[lo..hi]: go left if the range has at least k zeros. */
    public int kthSmallest(int lo, int hi, int k) {
        clearMarks();
        t.note("The " + ordinal(k) + " smallest of positions " + lo + " to " + hi);
        int l = lo;
        int r = hi + 1; // the range, as positions start <= l <= r <= end in the current node
        int start = 0;
        int end = n;
        int value = 0;
        for (int d = 0; d < levels; d++) {
            markRange(d, l, r, "active");
            int onesStart = table.get(ones(d), start);
            int onesL = table.get(ones(d), l);
            int onesR = table.get(ones(d), r);
            int onesEnd = table.get(ones(d), end);
            int zerosHere = (r - l) - (onesR - onesL);
            int zerosNode = (end - start) - (onesEnd - onesStart);
            if (k <= zerosHere) {
                t.note("Level " + d + ": " + zerosHere + " of the range have bit 0, and k = " + k + " ≤ " + zerosHere
                        + ": go left");
                l = start + (l - start) - (onesL - onesStart); // zeros before l in the node
                r = l + zerosHere;
                end = start + zerosNode;
            } else {
                t.note("Level " + d + ": " + zerosHere + " of the range have bit 0, and k = " + k + " > " + zerosHere
                        + ": skip them and go right");
                k -= zerosHere; // the zeros are all smaller
                l = start + zerosNode + (onesL - onesStart); // ones before l in the node
                r = l + (onesR - onesL);
                start += zerosNode;
                value |= 1 << (levels - 1 - d);
            }
            t.set("k", k);
        }
        markRange(levels, l, r, "path");
        t.set("answer", value);
        return value;
    }

    /** How many times c occurs in values[lo..hi]: follow c's bits down, keeping the part of the range that matches. */
    public int rank(int c, int lo, int hi) {
        clearMarks();
        t.note("How many " + c + "s in positions " + lo + " to " + hi);
        int l = lo;
        int r = hi + 1;
        int start = 0;
        int end = n;
        for (int d = 0; d < levels; d++) {
            markRange(d, l, r, "active");
            int bit = (c >> (levels - 1 - d)) & 1;
            int onesStart = table.get(ones(d), start);
            int onesL = table.get(ones(d), l);
            int onesR = table.get(ones(d), r);
            int onesEnd = table.get(ones(d), end);
            int zerosNode = (end - start) - (onesEnd - onesStart);
            t.note("Bit " + (levels - 1 - d) + " of " + c + " is " + bit + ": keep the part of the range with bit " + bit);
            if (bit == 0) {
                l = start + (l - start) - (onesL - onesStart);
                r = start + (r - start) - (onesR - onesStart);
                end = start + zerosNode;
            } else {
                l = start + zerosNode + (onesL - onesStart);
                r = start + zerosNode + (onesR - onesStart);
                start += zerosNode;
            }
            t.set("count", r - l);
        }
        markRange(levels, l, r, "path");
        t.set("answer", r - l);
        return r - l;
    }

    /** Mark positions l..r-1 of level d: where the query's values are at this level. */
    private void markRange(int d, int l, int r, String state) {
        for (int i = l; i < r; i++) {
            table.mark(level(d), i, state);
            marked.add(new int[] {level(d), i});
        }
    }

    private void clearMarks() {
        for (int[] cell : marked) {
            table.mark(cell[0], cell[1], "idle");
        }
        marked.clear();
    }

    private static void apply(WaveletTree tree, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "kth_smallest" -> tree.kthSmallest(operation.get(1).asInt(), operation.get(2).asInt(), operation.get(3).asInt());
            case "rank" -> tree.rank(operation.get(1).asInt(), operation.get(2).asInt(), operation.get(3).asInt());
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        WaveletTree tree = new WaveletTree(t, input.get("sigma").asInt(), input.get("values").asIntArray());
        for (Json operation : input.get("operations").asList()) {
            apply(tree, operation);
        }
    }
}
