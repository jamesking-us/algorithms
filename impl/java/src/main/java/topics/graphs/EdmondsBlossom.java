// Edmonds' blossom algorithm: a largest matching in any graph, shrinking odd cycles so that augmenting paths can be found.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.stream.Collectors;

/**
 * An undirected graph and a matching in it, grown one augmenting path at a time.
 *
 * <p>A search from a free root builds a tree of alternating paths. Even nodes are an even number of steps from the
 * root (the root itself, and nodes reached along a matched edge); odd nodes are reached along an unmatched edge. An
 * edge between two even nodes closes an odd cycle, a blossom: every node on it can be reached with an even number
 * of steps one way round or the other, so the whole cycle is treated as one even node, its base. {@code base[v]} is
 * the base of the outermost blossom holding v, and {@code parent} remembers how to walk round it when the path is
 * finally flipped.
 */
public final class EdmondsBlossom {
    private final TracedGraph g;
    private final Tracer t;
    private final int[] match; // each node's partner, or -1 if it is free
    private final int[] parent; // an odd node's predecessor on the alternating path back to the root
    private final int[] base;
    private final boolean[] even;
    private final boolean[] inBlossom;
    private int root = -1;
    private final TracedQueue queue;
    private final String[] nodeShown;
    private final String[][] edgeShown;

    EdmondsBlossom(TracedGraph g, Tracer t) {
        this.g = g;
        this.t = t;
        int n = g.size();
        match = new int[n];
        Arrays.fill(match, -1);
        parent = new int[n];
        Arrays.fill(parent, -1);
        base = new int[n];
        for (int v = 0; v < n; v++) {
            base[v] = v;
        }
        even = new boolean[n];
        inBlossom = new boolean[n];
        queue = t.queue("queue", "g");
        nodeShown = new String[n];
        Arrays.fill(nodeShown, "idle");
        edgeShown = new String[n][n];
        for (String[] row : edgeShown) {
            Arrays.fill(row, "idle");
        }
    }

    // -- what the picture shows ----------------------------------------------------------------

    /** Mark node v by its role in the search, if that changed. */
    private void paint(int v) {
        String state;
        if (v == root) {
            state = "pivot";
        } else if (inBlossom[v]) {
            state = "target";
        } else if (even[v]) {
            state = "frontier";
        } else if (parent[v] != -1) {
            state = "visited";
        } else if (match[v] != -1) {
            state = "path";
        } else {
            state = "idle";
        }
        if (!nodeShown[v].equals(state)) {
            nodeShown[v] = state;
            g.markNode(v, state);
        }
    }

    private void paintEdge(int u, int v, String state) {
        if (!edgeShown[u][v].equals(state)) {
            edgeShown[u][v] = state;
            edgeShown[v][u] = state;
            g.markEdge(u, v, state);
        }
    }

    private String names(List<Integer> nodes) {
        return nodes.stream().map(g::label).collect(Collectors.joining(" "));
    }

    // -- the search ----------------------------------------------------------------------------

    /** The base where the tree paths from two even nodes back to the root first meet. */
    private int commonBase(int a, int b) {
        boolean[] seen = new boolean[g.size()];
        while (true) {
            a = base[a];
            seen[a] = true;
            if (match[a] == -1) {
                break; // a is the root
            }
            a = parent[match[a]];
        }
        while (true) {
            b = base[b];
            if (seen[b]) {
                return b;
            }
            b = parent[match[b]];
        }
    }

    /**
     * Walk from even node v up to the base {@code top}, flagging the blossoms passed.
     *
     * <p>Each odd node on the way gets {@code child} as its new parent, so that later a path can leave it in the
     * other direction round the cycle.
     */
    private void markCycle(int v, int top, int child, boolean[] cycle) {
        while (base[v] != top) {
            cycle[base[v]] = true;
            cycle[base[match[v]]] = true;
            parent[v] = child;
            child = match[v];
            v = parent[match[v]];
        }
    }

    /** Edge v-w joins two even nodes: shrink the odd cycle it closes into one blossom. */
    private void shrink(int v, int w) {
        int n = g.size();
        int top = commonBase(v, w);
        boolean[] cycle = new boolean[n];
        markCycle(v, top, w, cycle);
        markCycle(w, top, v, cycle);
        paintEdge(v, w, "target");
        for (int i = 0; i < n; i++) {
            if (cycle[base[i]]) {
                base[i] = top;
                if (!even[i]) {
                    even[i] = true; // an odd node of the blossom can now be left by an unmatched edge
                    queue.push(i);
                }
            }
        }
        List<Integer> members = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            if (base[i] == top) {
                members.add(i);
            }
        }
        for (int i : members) {
            inBlossom[i] = true;
            paint(i);
        }
        t.note("Odd cycle: blossom " + names(members) + " shrinks into its base " + g.label(top) + ", an even node");
    }

    /** Search from a free root. Returns the free node an augmenting path reaches, or -1. */
    private int findPath(int start) {
        root = start;
        even[start] = true;
        paint(start);
        queue.push(start);
        while (!queue.isEmpty()) {
            int v = queue.pop();
            g.markNode(v, "active");
            nodeShown[v] = "active";
            for (int w : g.neighbors(v)) {
                if (base[v] == base[w] || match[v] == w) {
                    continue; // inside one blossom, or the matched edge already in the tree
                }
                if (w == start || (match[w] != -1 && parent[match[w]] != -1)) {
                    shrink(v, w); // w is even too
                } else if (parent[w] == -1) {
                    parent[w] = v;
                    paintEdge(v, w, "tree");
                    paint(w);
                    if (match[w] == -1) {
                        while (!queue.isEmpty()) {
                            queue.pop();
                        }
                        return w;
                    }
                    int partner = match[w];
                    even[partner] = true;
                    paint(partner);
                    queue.push(partner);
                }
            }
            paint(v);
        }
        return -1;
    }

    /** Flip every edge on the path from the root to the free node {@code end}. */
    private void augment(int end) {
        List<Integer> path = new ArrayList<>();
        for (int v = end; v != -1; v = match[parent[v]]) {
            path.add(v);
            path.add(parent[v]);
        }
        t.note("Augmenting path " + names(path) + ": every edge on it changes sides");
        int v = end;
        while (v != -1) {
            int previous = parent[v];
            int after = match[previous];
            if (after != -1) {
                paintEdge(previous, after, "idle");
            }
            match[v] = previous;
            match[previous] = v;
            paintEdge(v, previous, "path");
            v = after;
        }
    }

    /** Forget the search: only the matching stays on screen. */
    private void reset() {
        int n = g.size();
        root = -1;
        for (int v = 0; v < n; v++) {
            parent[v] = -1;
            base[v] = v;
            even[v] = false;
            inBlossom[v] = false;
        }
        for (int v = 0; v < n; v++) {
            paint(v);
        }
        for (TracedGraph.Edge e : g.edges()) {
            paintEdge(e.u(), e.v(), match[e.u()] == e.v() ? "path" : "idle");
        }
    }

    /** Start from the given matched pairs and search from every free node. Returns the number of pairs. */
    int grow(List<int[]> start) {
        for (int[] pair : start) {
            match[pair[0]] = pair[1];
            match[pair[1]] = pair[0];
            paintEdge(pair[0], pair[1], "path");
        }
        for (int v = 0; v < g.size(); v++) {
            paint(v);
        }
        int pairs = start.size();
        t.set("pairs", pairs);
        for (int free = 0; free < g.size(); free++) {
            if (match[free] == -1) {
                int end = findPath(free);
                if (end != -1) {
                    augment(end);
                    pairs += 1;
                    t.set("pairs", pairs);
                } else {
                    t.note("No augmenting path starts at " + g.label(free) + ": it stays free");
                }
                reset();
            }
        }
        return pairs;
    }

    /** Return each node's partner in a largest matching (-1 if it has none), starting from the pairs given. */
    public static int[] maximumMatching(TracedGraph g, Tracer t, List<int[]> start) {
        EdmondsBlossom blossom = new EdmondsBlossom(g, t);
        blossom.grow(start);
        return blossom.match;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Root");
        t.legend("frontier", "Even");
        t.legend("visited", "Odd");
        t.legend("target", "Blossom");
        t.legend("path", "Matched");
        TracedGraph g = t.graph("g", input.get("graph"));
        List<int[]> start = new ArrayList<>();
        for (Json pair : input.get("matching").asList()) {
            start.add(pair.asIntArray());
        }
        maximumMatching(g, t, start);
    }
}
