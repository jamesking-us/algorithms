// Optimal binary search tree: the search tree that makes the fewest comparisons when some keys are wanted more often.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * The best search tree for keys in increasing order, where key k is searched for frequencies[k] times.
 * The cost of a tree is the number of comparisons all those searches make together: a key at depth d,
 * counting the root as depth 1, costs d comparisons each time it is looked up.
 */
public final class OptimalBinarySearchTree {
    private final int[] keys;
    private final int[] frequencies;
    private final Tracer t;
    private final TracedGrid cost; // cost[i][j]: the best tree for keys i..j
    private final TracedGrid roots; // the key at the root of that tree
    private final int[][] root; // the same root, as a position among the keys
    private final TracedNodes tree;

    public OptimalBinarySearchTree(int[] keys, int[] frequencies, Tracer t) {
        this.keys = keys;
        this.frequencies = frequencies;
        this.t = t;
        List<String> labels = new ArrayList<>();
        for (int key : keys) {
            labels.add(String.valueOf(key));
        }
        cost = t.table("cost", labels, labels);
        roots = t.table("root", labels, labels);
        root = new int[keys.length][keys.length];
        tree = t.nodes("tree", "tree");
    }

    /** The position of the key at the root of the best tree for keys i..j. */
    public int root(int i, int j) {
        return root[i][j];
    }

    /** Fill both tables, shortest ranges first, and return the cost of the best tree for all the keys. */
    public int fill() {
        int n = keys.length;
        if (n == 0) {
            return 0;
        }
        int[] before = new int[n + 1]; // before[k]: the frequencies of the first k keys added up
        for (int k = 0; k < n; k++) {
            before[k + 1] = before[k] + frequencies[k];
            cost.set(k, k, frequencies[k]); // one key: it is the root, one comparison per search
            roots.set(k, k, keys[k]);
            root[k][k] = k;
        }

        for (int length = 2; length <= n; length++) {
            t.set("range length", length);
            for (int i = 0; i + length <= n; i++) {
                int j = i + length - 1;
                int best = -1;
                for (int r = i; r <= j; r++) { // try each key of the range as the root
                    int left = r > i ? cost.get(i, r - 1) : 0;
                    int right = r < j ? cost.get(r + 1, j) : 0;
                    if (best == -1 || left + right < best) { // on a tie the smaller key stays
                        best = left + right;
                        root[i][j] = r;
                    }
                }
                // Under a root, every key of the range is one level deeper: one more comparison per search.
                cost.set(i, j, best + before[j + 1] - before[i]);
                roots.set(i, j, keys[root[i][j]]);
            }
        }
        t.set("comparisons", cost.value(0, n - 1));
        return cost.value(0, n - 1);
    }

    /** Hang the best tree for keys i..j under parent: its root first, then the two sides of the root. */
    public void grow(int i, int j, TracedNode parent) {
        if (i > j) {
            return;
        }
        int r = root[i][j];
        roots.mark(i, j, "path");
        TracedNode node = tree.create(keys[r]);
        node.note("×" + frequencies[r]);
        if (parent == null) {
            tree.pointer("root", node);
        } else if (keys[r] < parent.peek()) {
            parent.setLeft(node);
        } else {
            parent.setRight(node);
        }
        grow(i, r - 1, node);
        grow(r + 1, j, node);
    }

    public static void run(Json input, Tracer t) {
        int[] keys = input.get("keys").asIntArray();
        OptimalBinarySearchTree best = new OptimalBinarySearchTree(keys, input.get("frequencies").asIntArray(), t);
        best.fill();
        best.grow(0, keys.length - 1, null);
    }
}
