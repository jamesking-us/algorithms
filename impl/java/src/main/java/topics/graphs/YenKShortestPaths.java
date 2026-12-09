// Yen's algorithm: the k cheapest loopless paths from a source to a target, each new one a detour from one found before.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class YenKShortestPaths {
    private YenKShortestPaths() {}

    /**
     * Dijkstra's algorithm on what is left of the graph: the cheapest path from source to target, or an empty list.
     *
     * <p>The next node to settle is the unsettled one with the smallest distance, the lower number on a tie.
     */
    static List<Integer> cheapestPath(TracedGraph g, int source, int target, boolean[] removedNode, boolean[][] removedEdge) {
        int n = g.size();
        double[] dist = new double[n];
        Arrays.fill(dist, Double.POSITIVE_INFINITY);
        int[] parent = new int[n];
        Arrays.fill(parent, -1);
        boolean[] done = new boolean[n];
        dist[source] = 0;
        while (true) {
            int u = -1;
            for (int v = 0; v < n; v++) {
                if (!done[v] && !removedNode[v] && dist[v] < Double.POSITIVE_INFINITY && (u == -1 || dist[v] < dist[u])) {
                    u = v;
                }
            }
            if (u == -1 || u == target) {
                break;
            }
            done[u] = true;
            for (int v : g.neighbors(u)) {
                if (removedNode[v] || removedEdge[u][v]) {
                    continue;
                }
                double candidate = dist[u] + g.weight(u, v);
                if (candidate < dist[v]) {
                    dist[v] = candidate;
                    parent[v] = u;
                }
            }
        }
        List<Integer> path = new ArrayList<>();
        if (dist[target] == Double.POSITIVE_INFINITY) {
            return path;
        }
        path.add(target);
        while (path.get(path.size() - 1) != source) {
            path.add(parent[path.get(path.size() - 1)]);
        }
        Collections.reverse(path);
        return path;
    }

    static int pathCost(TracedGraph g, List<Integer> path) {
        double total = 0;
        for (int i = 0; i < path.size() - 1; i++) {
            total += g.weight(path.get(i), path.get(i + 1));
        }
        return (int) total;
    }

    /** The path as its node labels, e.g. "C-E-F-H (cost 5)". */
    static String describe(TracedGraph g, List<Integer> path) {
        List<String> labels = new ArrayList<>();
        for (int v : path) {
            labels.add(g.label(v));
        }
        return String.join("-", labels) + " (cost " + pathCost(g, path) + ")";
    }

    static final class Yen {
        final TracedGraph g;
        final Tracer t;
        final List<List<Integer>> found = new ArrayList<>(); // the paths found so far, cheapest first
        final List<List<Integer>> candidates = new ArrayList<>(); // every candidate ever offered: its number is its place here
        final TracedPriorityQueue queue;
        final boolean[][] inFound; // edges on a path found so far

        Yen(TracedGraph g, Tracer t) {
            this.g = g;
            this.t = t;
            queue = t.priorityQueue("candidates");
            inFound = new boolean[g.size()][g.size()];
        }

        void accept(List<Integer> path) {
            found.add(path);
            for (int i = 0; i < path.size() - 1; i++) {
                inFound[path.get(i)][path.get(i + 1)] = true;
                if (!g.directed()) {
                    inFound[path.get(i + 1)][path.get(i)] = true;
                }
                g.markEdge(path.get(i), path.get(i + 1), "path");
            }
            t.set("path " + found.size(), describe(g, path));
        }

        /** Put an edge back as it was: part of a path found, or plain. */
        void restore(int u, int v) {
            g.markEdge(u, v, inFound[u][v] ? "path" : "idle");
        }

        /** Leave the previous path at its node i, and find the cheapest way to the target that is not a path found already. */
        void spur(List<Integer> previous, int i, int target) {
            int n = g.size();
            List<Integer> root = new ArrayList<>(previous.subList(0, i + 1));
            int spurNode = previous.get(i);
            boolean[] removedNode = new boolean[n];
            boolean[][] removedEdge = new boolean[n][n];
            // The root path may not be crossed again, and no found path that shares the root may be followed onwards.
            for (int v : root.subList(0, root.size() - 1)) {
                removedNode[v] = true;
            }
            for (List<Integer> path : found) {
                if (path.size() > i + 1 && path.subList(0, i + 1).equals(root)) {
                    removedEdge[path.get(i)][path.get(i + 1)] = true;
                }
            }

            g.markNode(spurNode, "pivot");
            for (int k = 0; k < i; k++) {
                g.markNode(root.get(k), "rejected");
                g.markEdge(root.get(k), root.get(k + 1), "tree");
            }
            List<int[]> removed = new ArrayList<>();
            for (int u = 0; u < n; u++) {
                for (int v = 0; v < n; v++) {
                    if (removedEdge[u][v]) {
                        removed.add(new int[] {u, v});
                    }
                }
            }
            for (int[] edge : removed) {
                g.markEdge(edge[0], edge[1], "rejected");
            }

            List<Integer> detour = cheapestPath(g, spurNode, target, removedNode, removedEdge);
            if (!detour.isEmpty()) {
                for (int k = 0; k < detour.size() - 1; k++) {
                    g.markEdge(detour.get(k), detour.get(k + 1), "frontier");
                }
                List<Integer> whole = new ArrayList<>(root.subList(0, root.size() - 1));
                whole.addAll(detour);
                if (candidates.contains(whole)) {
                    t.note("Spur from " + g.label(spurNode) + " gives " + describe(g, whole) + " again: it is already a candidate");
                } else {
                    candidates.add(whole);
                    queue.push(candidates.size(), pathCost(g, whole));
                    t.note("Spur from " + g.label(spurNode) + ": candidate " + candidates.size() + " is " + describe(g, whole));
                }
                for (int k = 0; k < detour.size() - 1; k++) {
                    restore(detour.get(k), detour.get(k + 1));
                }
            } else {
                t.note("Spur from " + g.label(spurNode) + ": with those edges removed the target cannot be reached");
            }

            for (int[] edge : removed) {
                restore(edge[0], edge[1]);
            }
            for (int k = 0; k < i; k++) {
                g.markNode(root.get(k), "idle");
                restore(root.get(k), root.get(k + 1));
            }
            g.markNode(spurNode, "idle");
        }
    }

    /** Return up to k loopless paths from source to target, cheapest first. */
    public static List<List<Integer>> yen(TracedGraph g, Tracer t, int source, int target, int k) {
        Yen search = new Yen(g, t);
        g.markNode(target, "target");
        boolean[] nothingRemoved = new boolean[g.size()];
        boolean[][] noEdgeRemoved = new boolean[g.size()][g.size()];
        List<Integer> first = cheapestPath(g, source, target, nothingRemoved, noEdgeRemoved);
        if (first.isEmpty()) {
            t.note("The target cannot be reached at all");
            return search.found;
        }
        search.accept(first);
        while (search.found.size() < k) {
            List<Integer> previous = search.found.get(search.found.size() - 1);
            for (int i = 0; i < previous.size() - 1; i++) {
                search.spur(previous, i, target);
            }
            if (search.queue.isEmpty()) {
                t.note("No candidates are left: there are only " + search.found.size() + " loopless paths");
                break;
            }
            int best = search.queue.pop();
            search.accept(search.candidates.get(best - 1));
        }
        return search.found;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Spur node");
        t.legend("tree", "Root path");
        t.legend("rejected", "Removed");
        t.legend("frontier", "Detour");
        t.legend("path", "Path found");
        TracedGraph g = t.graph("g", input.get("graph"));
        yen(g, t, input.get("source").asInt(), input.get("target").asInt(), input.get("k").asInt());
    }
}
