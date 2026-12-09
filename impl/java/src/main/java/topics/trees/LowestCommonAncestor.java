// Lowest common ancestor by binary lifting: a table of every node's 1st, 2nd, 4th, 8th... ancestor lets two nodes climb to where their paths meet in O(log n) jumps.
package topics.trees;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Answers lowest-common-ancestor queries on a rooted tree.
 *
 * <p>up[k][v] is the ancestor 2^k levels above v. The root counts as its own parent, so a
 * jump past the top stops at the root. Each row follows from the row above:
 * up[k][v] = up[k - 1][up[k - 1][v]], two jumps of half the length.
 */
public final class LowestCommonAncestor {
    private final Tracer t;
    private final TracedGraph tree;
    private final int n;
    private final int levels;
    private final TracedGrid up;
    private final int[] depth;
    private final List<Integer> marked = new ArrayList<>(); // nodes the last query marked

    public LowestCommonAncestor(Tracer t, TracedGraph tree, int root) {
        this.t = t;
        this.tree = tree;
        n = tree.size();
        int rowsNeeded = 1;
        while ((1 << rowsNeeded) < n) {
            rowsNeeded++; // jumps of 1, 2, ..., 2^(levels - 1) add up to at least n - 1, the deepest depth
        }
        levels = rowsNeeded;
        List<String> rows = new ArrayList<>();
        for (int k = 0; k < levels; k++) {
            rows.add((1 << k) + " up");
        }
        List<String> cols = new ArrayList<>();
        for (int v = 0; v < n; v++) {
            cols.add(tree.label(v));
        }
        up = t.table("up", rows, cols);
        depth = new int[n];
        parents(root);
        fill();
    }

    /** Breadth-first from the root: every node's depth (beside it) and parent (row 1 up). */
    private void parents(int root) {
        t.note("Breadth-first from the root: the depth of each node, and its parent in row 1 up");
        TracedQueue queue = t.queue("queue", "tree");
        boolean[] seen = new boolean[n];
        seen[root] = true;
        tree.setValue(root, 0);
        up.set(0, root, root); // the root is its own parent
        queue.push(root);
        while (!queue.isEmpty()) {
            int u = queue.pop();
            for (int v : tree.neighbors(u)) {
                if (!seen[v]) {
                    seen[v] = true;
                    depth[v] = depth[u] + 1;
                    tree.setValue(v, depth[v]);
                    up.set(0, v, u);
                    queue.push(v);
                }
            }
        }
    }

    /** Row k from row k - 1: going up 2^k is going up 2^(k-1) twice. */
    private void fill() {
        for (int k = 1; k < levels; k++) {
            t.note("Row " + (1 << k) + " up: " + (1 << (k - 1)) + " up, then " + (1 << (k - 1)) + " up again from there");
            for (int v = 0; v < n; v++) {
                int halfway = up.get(k - 1, v);
                int above = up.get(k - 1, halfway);
                up.set(k, v, above);
            }
        }
    }

    /** The deepest node that is an ancestor of both a and b (a node counts as its own ancestor). */
    public int lca(int a, int b) {
        for (int node : marked) {
            tree.markNode(node, "idle");
        }
        marked.clear();
        t.note("Lowest common ancestor of " + tree.label(a) + " and " + tree.label(b));
        mark(a, "active");
        mark(b, "active");
        if (depth[a] < depth[b]) {
            int deeper = b; // let a be the deeper one
            b = a;
            a = deeper;
        }
        int diff = depth[a] - depth[b];
        if (diff > 0) {
            t.note(tree.label(a) + " is " + diff + " levels deeper: lift it by the powers of two that add up to " + diff);
        }
        for (int k = 0; k < levels; k++) {
            if (((diff >> k) & 1) == 1) {
                int above = up.get(k, a);
                climb(a, above);
                a = above;
            }
        }
        if (a == b) {
            t.note("They meet: one node was an ancestor of the other");
        } else {
            t.note("Same depth, different nodes: lift both by each power of two, largest first, unless they would meet");
            for (int k = levels - 1; k >= 0; k--) {
                int aboveA = up.get(k, a);
                int aboveB = up.get(k, b);
                if (aboveA != aboveB) { // still below the meeting point: take the jump
                    climb(a, aboveA);
                    climb(b, aboveB);
                    a = aboveA;
                    b = aboveB;
                }
            }
            int parent = up.get(0, a); // a and b are now children of the answer
            mark(a, "visited");
            mark(b, "visited");
            a = parent;
        }
        mark(a, "path");
        t.set("lca", tree.label(a));
        return a;
    }

    /** Show a climber leaving one node for another. */
    private void climb(int oldNode, int newNode) {
        mark(oldNode, "visited");
        mark(newNode, "active");
    }

    private void mark(int node, String state) {
        tree.markNode(node, state);
        if (!marked.contains(node)) {
            marked.add(node);
        }
    }

    public static void run(Json input, Tracer t) {
        TracedGraph tree = t.graph("tree", input.get("tree"));
        LowestCommonAncestor lifting = new LowestCommonAncestor(t, tree, input.get("root").asInt());
        for (Json query : input.get("queries").asList()) {
            lifting.lca(query.get(0).asInt(), query.get(1).asInt());
        }
    }
}
