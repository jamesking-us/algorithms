// IDA*: depth-first searches that give up beyond a bound on cost so far plus estimated cost to go, raising the bound each time.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class IdaStar {
    private IdaStar() {}

    /** A cheapest path (empty if there is none), the number of rounds, and the node expansions over all rounds. */
    public record Result(List<Integer> path, int rounds, int expanded) {}

    /** Depth-first searches from one source, each cut off where cost so far plus estimate exceeds a bound. */
    private static final class BoundedSearch {
        private final TracedGraph g;
        private final Tracer t;
        private final TracedGrid estimate; // one row: the estimated cost from each node to the goal
        private final int goal;
        private final boolean[] onPath;
        private final List<Integer> touched = new ArrayList<>(); // the nodes shown in this round

        final List<Integer> path = new ArrayList<>(); // filled in backwards once the goal is found
        Integer nextBound = null; // the smallest f that went over the bound in this round
        int expanded = 0;
        int routeCost = 0; // what the route found costs

        BoundedSearch(TracedGraph g, Tracer t, TracedGrid estimate, int goal) {
            this.g = g;
            this.t = t;
            this.estimate = estimate;
            this.goal = goal;
            this.onPath = new boolean[g.size()];
        }

        /** Depth-first search from u, reached at this cost, that never revisits its own path. Returns whether it reached the goal. */
        boolean search(int u, int cost, int bound) {
            int h = estimate.get(0, u);
            int f = cost + h;
            g.setValue(u, f);
            if (!touched.contains(u)) {
                touched.add(u);
            }
            if (f > bound) {
                g.markNode(u, "rejected"); // over the bound: this round goes no further here
                if (nextBound == null || f < nextBound) {
                    nextBound = f;
                    t.set("next bound", f);
                }
                return false;
            }
            if (u == goal) {
                path.add(u);
                routeCost = cost;
                return true;
            }

            g.markNode(u, "active");
            onPath[u] = true;
            expanded++;
            for (int v : g.neighbors(u)) {
                if (!onPath[v]) {
                    g.markEdge(u, v, "tree");
                    if (search(v, cost + (int) g.weight(u, v), bound)) {
                        path.add(u);
                        return true;
                    }
                    g.markEdge(u, v, "idle");
                }
            }
            onPath[u] = false;
            g.markNode(u, "visited");
            return false;
        }

        /** Wipe this round's numbers and marks before the next round starts again from the source. */
        void clear() {
            for (int u : touched) {
                g.clearValue(u);
                g.markNode(u, u == goal ? "target" : "idle");
            }
            touched.clear();
        }
    }

    /**
     * Return the nodes of a cheapest path from source to goal (empty if there is none),
     * the number of rounds, and the number of node expansions over all rounds.
     */
    public static Result findPath(TracedGraph g, Tracer t, TracedGrid estimate, int source, int goal) {
        BoundedSearch search = new BoundedSearch(g, t, estimate, goal);
        g.markNode(goal, "target");
        int bound = estimate.get(0, source);
        int rounds = 0;
        while (true) {
            rounds++;
            t.set("round", rounds);
            t.set("bound", bound);
            search.nextBound = null;
            t.set("next bound", null);
            boolean found = search.search(source, 0, bound);
            t.set("expanded", search.expanded);
            if (found) {
                List<Integer> path = new ArrayList<>(search.path);
                Collections.reverse(path);
                for (int k = 0; k < path.size(); k++) {
                    g.markNode(path.get(k), "path");
                    if (k > 0) {
                        g.markEdge(path.get(k - 1), path.get(k), "path");
                    }
                }
                t.set("route cost", search.routeCost);
                return new Result(path, rounds, search.expanded);
            }
            if (search.nextBound == null) {
                t.note("Nothing went over the bound, so every route has been tried: there is no route to the goal");
                return new Result(List.of(), rounds, search.expanded);
            }
            search.clear();
            bound = search.nextBound;
        }
    }

    public static void run(Json input, Tracer t) {
        TracedGraph g = t.graph("g", input.get("graph"));
        TracedGrid estimate = t.grid("estimate", input.get("estimate"));
        findPath(g, t, estimate, input.get("source").asInt(), input.get("goal").asInt());
    }
}
