// Chu-Liu/Edmonds: the cheapest set of edges that reaches every node from a root, by choosing and contracting cycles.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

/**
 * A directed weighted graph, the root, and what the contractions have done to it so far. An edge of a
 * contracted graph is still one of the original edges, with its ends renamed: a node made by
 * contracting a cycle gets a new number from n upwards.
 */
public final class ChuLiuEdmonds {
    /** An edge of a contracted graph: one of the original edges, k, with its ends as numbered in that graph. */
    private record LevelEdge(int u, int v, int w, int k) {}

    private final TracedGraph g;
    private final Tracer t;
    private final int root;
    private final int[] tail;
    private final int[] head;
    private final int[] original;
    private final String[] state; // how each edge is marked
    private final List<List<Integer>> members = new ArrayList<>(); // the original nodes inside each node, contracted ones included
    private final int[] taken; // how much has been taken off every edge into each original node
    private int contractions;

    public ChuLiuEdmonds(TracedGraph g, Tracer t, int root) {
        this.g = g;
        this.t = t;
        this.root = root;
        List<TracedGraph.Edge> edges = g.edges();
        this.tail = new int[edges.size()];
        this.head = new int[edges.size()];
        this.original = new int[edges.size()];
        this.state = new String[edges.size()];
        for (int k = 0; k < edges.size(); k++) {
            tail[k] = edges.get(k).u();
            head[k] = edges.get(k).v();
            original[k] = (int) edges.get(k).weight();
            state[k] = "idle";
        }
        for (int u = 0; u < g.size(); u++) {
            members.add(List.of(u));
        }
        this.taken = new int[g.size()];
    }

    private void paint(int k, String to) {
        if (!state[k].equals(to)) {
            state[k] = to;
            g.markEdge(tail[k], head[k], to);
        }
    }

    private String names(List<Integer> group) {
        List<Integer> sorted = new ArrayList<>(group);
        Collections.sort(sorted);
        StringBuilder text = new StringBuilder(g.label(sorted.get(0)));
        for (int i = 1; i < sorted.size(); i++) {
            text.append(i + 1 == sorted.size() ? " and " : ", ").append(g.label(sorted.get(i)));
        }
        return text.toString();
    }

    /** The original edges of a cheapest arborescence of this graph, or null if some node cannot be reached. */
    private List<Integer> solve(List<Integer> nodes, List<LevelEdge> edges, int depth) {
        t.enter("solve", "depth", depth, "nodes", nodes.size());
        // Every node but the root takes its cheapest incoming edge (the first, if several tie).
        int[] cheapest = new int[members.size()]; // an index into `edges`
        Arrays.fill(cheapest, -1);
        for (int i = 0; i < edges.size(); i++) {
            LevelEdge e = edges.get(i);
            if (e.v() != root) {
                g.inspect(tail[e.k()], head[e.k()]);
                if (cheapest[e.v()] == -1 || e.w() < edges.get(cheapest[e.v()]).w()) {
                    cheapest[e.v()] = i;
                }
            }
        }
        for (int v : nodes) {
            if (v == root) {
                continue;
            }
            if (cheapest[v] == -1) {
                t.note("No edge leads into " + names(members.get(v)) + " from anywhere else, so the root cannot reach it");
                for (int x : members.get(v)) {
                    g.markNode(x, "rejected");
                }
                t.exit();
                return null;
            }
            paint(edges.get(cheapest[v]).k(), "frontier");
        }

        int[] parent = new int[members.size()];
        Arrays.fill(parent, -1);
        for (int v : nodes) {
            if (v != root) {
                parent[v] = edges.get(cheapest[v]).u();
            }
        }
        List<Integer> cycle = findCycle(nodes, parent);
        if (cycle.isEmpty()) {
            t.exit();
            List<Integer> chosen = new ArrayList<>();
            for (int v : nodes) {
                if (v != root) {
                    chosen.add(edges.get(cheapest[v]).k());
                }
            }
            return chosen;
        }

        // Contract the cycle into one new node. An edge entering the cycle at v now costs what it
        // would add to the cycle: its weight less the weight of v's own choice, which it replaces.
        boolean[] inside = new boolean[members.size() + 1];
        List<Integer> group = new ArrayList<>();
        for (int v : cycle) {
            inside[v] = true;
            group.addAll(members.get(v));
        }
        t.note("The cheapest edges into " + names(group) + " form a cycle: contract it into one node");
        for (int v : cycle) {
            paint(edges.get(cheapest[v]).k(), "active");
        }
        int merged = members.size();
        members.add(group);
        contractions++;
        List<LevelEdge> contracted = new ArrayList<>();
        for (LevelEdge e : edges) {
            if (inside[e.u()] && inside[e.v()]) {
                if (!state[e.k()].equals("active")) {
                    paint(e.k(), "rejected"); // inside the cycle: it can never be needed
                }
            } else if (inside[e.v()]) {
                int reduced = e.w() - edges.get(cheapest[e.v()]).w();
                if (reduced != e.w()) {
                    g.setWeight(tail[e.k()], head[e.k()], reduced);
                }
                contracted.add(new LevelEdge(e.u(), merged, reduced, e.k()));
            } else if (inside[e.u()]) {
                contracted.add(new LevelEdge(merged, e.v(), e.w(), e.k()));
            } else {
                contracted.add(e);
            }
        }
        for (int v : cycle) {
            for (int x : members.get(v)) {
                taken[x] += edges.get(cheapest[v]).w();
                g.setValue(x, taken[x]);
            }
        }
        List<Integer> rest = new ArrayList<>();
        for (int v : nodes) {
            if (!inside[v]) {
                rest.add(v);
            }
        }
        rest.add(merged);

        List<Integer> chosen = solve(rest, contracted, depth + 1);
        if (chosen == null) {
            t.exit();
            return null;
        }
        // Expand: exactly one chosen edge enters the cycle. At the node where it enters, it
        // replaces that node's own choice; every other edge of the cycle stays.
        int[] headHere = new int[original.length];
        for (LevelEdge e : edges) {
            headHere[e.k()] = e.v();
        }
        int entry = -1;
        for (int k : chosen) {
            if (inside[headHere[k]]) {
                entry = k;
            }
        }
        int dropped = edges.get(cheapest[headHere[entry]]).k();
        t.note("Expand " + names(group) + ": " + g.label(tail[entry]) + " → " + g.label(head[entry]) + " enters it, so "
                + g.label(tail[dropped]) + " → " + g.label(head[dropped]) + " leaves the cycle");
        paint(dropped, "rejected");
        t.exit();
        for (int v : cycle) {
            if (edges.get(cheapest[v]).k() != dropped) {
                chosen.add(edges.get(cheapest[v]).k());
            }
        }
        return chosen;
    }

    /** Follow each node's chosen edge backwards. Return the nodes of the first cycle met, in edge order, or none. */
    private List<Integer> findCycle(List<Integer> nodes, int[] parent) {
        int[] walk = new int[members.size()]; // which walk first reached each node
        Arrays.fill(walk, -1);
        for (int number = 0; number < nodes.size(); number++) {
            int v = nodes.get(number);
            while (v != root && walk[v] == -1) {
                walk[v] = number;
                v = parent[v];
            }
            if (v != root && walk[v] == number) {
                List<Integer> cycle = new ArrayList<>(List.of(v));
                for (int u = parent[v]; u != v; u = parent[u]) {
                    cycle.add(u);
                }
                Collections.reverse(cycle);
                return cycle;
            }
        }
        return List.of();
    }

    /** How many cycles were contracted. */
    public int contractions() {
        return contractions;
    }

    /**
     * Return the edges (indices in input order) of a cheapest arborescence rooted at the root, or null
     * if some node cannot be reached.
     */
    public List<Integer> minArborescence() {
        g.markNode(root, "pivot");
        List<LevelEdge> edges = new ArrayList<>();
        for (int k = 0; k < original.length; k++) {
            edges.add(new LevelEdge(tail[k], head[k], original[k], k));
        }
        List<Integer> nodes = new ArrayList<>();
        for (int u = 0; u < g.size(); u++) {
            nodes.add(u);
        }
        List<Integer> chosen = solve(nodes, edges, 0);
        if (chosen == null) {
            return null;
        }

        // Show the answer on the original weights.
        for (int u = 0; u < g.size(); u++) {
            if (taken[u] > 0) {
                g.clearValue(u);
            }
        }
        for (int k = 0; k < original.length; k++) {
            if ((int) g.weight(tail[k], head[k]) != original[k]) {
                g.setWeight(tail[k], head[k], original[k]);
            }
        }
        boolean[] inAnswer = new boolean[original.length];
        int total = 0;
        for (int k : chosen) {
            inAnswer[k] = true;
            total += original[k];
        }
        for (int k = 0; k < original.length; k++) {
            if (inAnswer[k]) {
                paint(k, "tree");
            } else if (!state[k].equals("rejected")) {
                paint(k, "idle");
            }
        }
        t.set("total weight", total);
        Collections.sort(chosen);
        return chosen;
    }

    public static void run(Json input, Tracer t) {
        new ChuLiuEdmonds(t.graph("g", input.get("graph")), t, input.get("root").asInt()).minArborescence();
    }
}
