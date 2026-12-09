// Heavy-light decomposition: cut a tree into chains so that any path crosses only O(log n) of them, and lay each chain out as one stretch of an array.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * Path sums on a rooted tree whose nodes carry values.
 *
 * <p>Every node's heavy child is the child with the largest subtree; the edge to it is heavy and
 * the edges to its other children are light. Heavy edges join into chains. The chains are laid out
 * one after another in `base`, each from its top node down, so every chain, and every stretch of
 * one, is a contiguous range. Going down a light edge at least halves the subtree, so a path from
 * any node to the root crosses at most log2(n) light edges.
 */
public final class HeavyLightDecomposition {
    private static final int NONE = -1;

    private final Tracer t;
    private final TracedGraph tree;
    private final TracedArray values;
    private final int n;
    private final int[] parent;
    private final int[] depth;
    private final int[] size;
    private final int[] heavy;
    private final List<List<Integer>> children = new ArrayList<>();
    private final int[] head; // the top node of each node's chain
    private final int[] pos; // each node's position in base
    private final int[] nodeAt; // the node at each position of base
    private final TracedArray base;
    private final TracedArray prefix;
    private int nextPos = 0;
    private final List<Integer> marked = new ArrayList<>(); // nodes the last query marked

    public HeavyLightDecomposition(Tracer t, TracedGraph tree, int root, TracedArray values) {
        this.t = t;
        this.tree = tree;
        this.values = values;
        n = tree.size();
        parent = new int[n];
        Arrays.fill(parent, NONE);
        depth = new int[n];
        size = new int[n];
        heavy = new int[n];
        Arrays.fill(heavy, NONE);
        for (int u = 0; u < n; u++) {
            children.add(new ArrayList<>());
        }
        head = new int[n];
        pos = new int[n];
        nodeAt = new int[n];
        base = t.array("base", new int[n]);
        prefix = t.array("prefix", new int[n + 1]);
        t.legend("tree", "Heavy edge");
        t.legend("pivot", "Chain head");
        t.note("Depth-first: the size of every subtree (beside each node), and each node's heavy child");
        sizes(root);
        t.note("Lay out the chains: follow heavy edges first, so a chain fills consecutive positions (now beside each node)");
        tree.markNode(root, "pivot");
        decompose(root, root);
        prefixSums();
    }

    /** The size of u's subtree, and its heavy child: the child with the largest subtree (the first, on a tie). */
    private void sizes(int u) {
        size[u] = 1;
        for (int v : tree.neighbors(u)) {
            if (v == parent[u]) {
                continue;
            }
            parent[v] = u;
            depth[v] = depth[u] + 1;
            children.get(u).add(v);
            sizes(v);
            size[u] += size[v];
            if (heavy[u] == NONE || size[v] > size[heavy[u]]) {
                heavy[u] = v;
            }
        }
        tree.setValue(u, size[u]);
    }

    /** Give u the next position, continue its chain down the heavy edge, then start a new chain at each light child. */
    private void decompose(int u, int chainHead) {
        head[u] = chainHead;
        pos[u] = nextPos;
        nodeAt[nextPos] = u;
        nextPos++;
        tree.setValue(u, pos[u]);
        int value = values.get(u);
        base.set(pos[u], value);
        if (heavy[u] != NONE) {
            tree.markEdge(u, heavy[u], "tree");
            decompose(heavy[u], chainHead);
        }
        for (int v : children.get(u)) {
            if (v != heavy[u]) {
                tree.markNode(v, "pivot"); // a light child starts a chain of its own
                decompose(v, v);
            }
        }
    }

    /** prefix[i] is the sum of base[0..i-1], so any stretch of base sums with two reads. */
    private void prefixSums() {
        t.note("Prefix sums over base: the sum of base[l..r] is prefix[r + 1] - prefix[l]");
        int running = 0;
        for (int i = 0; i < n; i++) {
            running += base.get(i);
            prefix.set(i + 1, running);
        }
    }

    /** The sum of the values on the path from u to v: one chain segment at a time. */
    public int pathSum(int u, int v) {
        for (int node : marked) {
            tree.markNode(node, head[node] == node ? "pivot" : "idle");
        }
        marked.clear();
        t.note("Path from " + tree.label(u) + " to " + tree.label(v));
        mark(u, "target");
        mark(v, "target");
        int total = 0;
        int segments = 0;
        while (head[u] != head[v]) {
            // The node whose chain head is deeper climbs: its whole stretch up to that head is on the path.
            if (depth[head[u]] < depth[head[v]]) {
                int swap = u;
                u = v;
                v = swap;
            }
            int top = head[u];
            total += segment(pos[top], pos[u]);
            segments++;
            t.set("segments", segments);
            u = parent[top]; // cross the light edge above the chain
        }
        if (depth[u] > depth[v]) {
            int swap = u;
            u = v;
            v = swap;
        }
        t.note("Both ends are on one chain now: one last stretch");
        total += segment(pos[u], pos[v]);
        segments++;
        t.set("segments", segments);
        t.set("sum", total);
        base.range("segment", 0, -1);
        return total;
    }

    /** The sum of base[lo..hi], a stretch of one chain, from two prefix sums. */
    private int segment(int lo, int hi) {
        base.range("segment", lo, hi);
        for (int i = lo; i <= hi; i++) {
            mark(nodeAt[i], "path");
        }
        int upper = prefix.get(hi + 1);
        int lower = prefix.get(lo);
        return upper - lower;
    }

    private void mark(int node, String state) {
        tree.markNode(node, state);
        if (!marked.contains(node)) {
            marked.add(node);
        }
    }

    public static void run(Json input, Tracer t) {
        TracedGraph tree = t.graph("tree", input.get("tree"));
        TracedArray values = t.array("values", input.get("values").asIntArray());
        HeavyLightDecomposition decomposition = new HeavyLightDecomposition(t, tree, input.get("root").asInt(), values);
        for (Json query : input.get("queries").asList()) {
            decomposition.pathSum(query.get(0).asInt(), query.get(1).asInt());
        }
    }
}
