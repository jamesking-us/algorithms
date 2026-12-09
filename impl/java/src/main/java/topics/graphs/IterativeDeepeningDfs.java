// Iterative deepening depth-first search: depth-limited searches with limits 0, 1, 2, ... until one finds the target.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class IterativeDeepeningDfs {
    private IterativeDeepeningDfs() {}

    /** A fewest-edges path (empty if there is none) and the number of nodes visited. */
    public record Result(List<Integer> path, int visited) {}

    /** Depth-limited searches from one source. Each remembers only the path it is on. */
    private static final class Deepening {
        private final TracedGraph g;
        private final Tracer t;
        private final int target;
        private final List<List<Integer>> beyond = new ArrayList<>(); // untraced: is there anything past a node?
        private final boolean[] onPath;
        private final int[] visits; // how often each node has been visited, over all rounds
        private final List<Integer> touched = new ArrayList<>(); // the nodes marked in this round

        int total = 0;
        final List<Integer> path = new ArrayList<>(); // filled in backwards once the target is found
        boolean cutOff = false;

        Deepening(TracedGraph g, Tracer t, int target) {
            this.g = g;
            this.t = t;
            this.target = target;
            for (int u = 0; u < g.size(); u++) {
                beyond.add(new ArrayList<>());
            }
            for (TracedGraph.Edge edge : g.edges()) {
                beyond.get(edge.u()).add(edge.v());
                if (!g.directed()) {
                    beyond.get(edge.v()).add(edge.u());
                }
            }
            onPath = new boolean[g.size()];
            visits = new int[g.size()];
        }

        /**
         * Depth-first search from u that goes at most {@code budget} more edges and never revisits its own path.
         * Returns whether it reached the target. Sets cutOff if it stopped at a node with more beyond it.
         */
        boolean search(int u, int budget) {
            t.enter("search", "node", g.label(u), "budget", budget);
            visits[u]++;
            total++;
            g.setValue(u, visits[u]);
            if (u == target) {
                path.add(u);
                t.exit();
                return true;
            }
            touched.add(u);
            if (budget == 0) {
                if (beyond.get(u).stream().anyMatch(v -> !onPath[v])) {
                    cutOff = true; // the limit stopped us here: a deeper round may find more
                    g.markNode(u, "frontier");
                } else {
                    g.markNode(u, "visited");
                }
                t.exit();
                return false;
            }

            g.markNode(u, "active");
            onPath[u] = true;
            for (int v : g.neighbors(u)) {
                if (!onPath[v]) {
                    g.markEdge(u, v, "tree");
                    if (search(v, budget - 1)) {
                        path.add(u);
                        t.exit();
                        return true;
                    }
                    g.markEdge(u, v, "idle");
                }
            }
            onPath[u] = false;
            g.markNode(u, "visited");
            t.exit();
            return false;
        }

        /** Forget this round's marks before the next round starts again from the source. */
        void clear() {
            for (int u : touched) {
                g.markNode(u, "idle");
            }
            touched.clear();
        }
    }

    /** Return a fewest-edges path from source to target (empty if there is none) and the number of nodes visited. */
    public static Result search(TracedGraph g, Tracer t, int source, int target) {
        Deepening search = new Deepening(g, t, target);
        g.markNode(target, "target");
        int limit = 0;
        while (true) {
            t.set("limit", limit);
            int before = search.total;
            search.cutOff = false;
            boolean found = search.search(source, limit);
            t.set("visited this round", search.total - before);
            t.set("visited in all", search.total);
            if (found) {
                List<Integer> path = new ArrayList<>(search.path);
                Collections.reverse(path);
                for (int k = 0; k < path.size(); k++) {
                    g.markNode(path.get(k), "path");
                    if (k > 0) {
                        g.markEdge(path.get(k - 1), path.get(k), "path");
                    }
                }
                return new Result(path, search.total);
            }
            if (!search.cutOff) {
                t.note("Nothing was cut off by the limit, so every reachable node has been seen: there is no route");
                return new Result(List.of(), search.total);
            }
            search.clear();
            limit++;
        }
    }

    public static void run(Json input, Tracer t) {
        search(t.graph("g", input.get("graph")), t, input.get("source").asInt(), input.get("target").asInt());
    }
}
