// Stoer-Wagner minimum cut: order the nodes by how tightly each joins the ones before it, then merge the last two.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

/**
 * An undirected weighted graph whose nodes can be merged. Each surviving node stands for a group of
 * the original nodes. weight[a][b] is the total weight of the edges between groups a and b, and one of
 * those edges, carrier[a][b], is shown with that total; any others between the two groups are ruled out.
 */
public final class StoerWagnerMinCut {
    private final TracedGraph g;
    private final Tracer t;
    private final int n;
    private final int[] tail;
    private final int[] head;
    private final int[] original;
    private final int[][] weight;
    private final int[][] carrier; // an edge between the two groups, or -1
    private final List<List<Integer>> members = new ArrayList<>();
    private final boolean[] alive;
    private final boolean[] shown; // whether the node has a number beside it
    private final boolean[] absorbed; // whether the edge is ruled out
    private boolean[] onSide;

    public StoerWagnerMinCut(TracedGraph g, Tracer t) {
        this.g = g;
        this.t = t;
        this.n = g.size();
        List<TracedGraph.Edge> edges = g.edges();
        this.tail = new int[edges.size()];
        this.head = new int[edges.size()];
        this.original = new int[edges.size()];
        this.weight = new int[n][n];
        this.carrier = new int[n][n];
        for (int[] row : carrier) {
            Arrays.fill(row, -1);
        }
        for (int k = 0; k < edges.size(); k++) {
            int u = edges.get(k).u();
            int v = edges.get(k).v();
            tail[k] = u;
            head[k] = v;
            original[k] = (int) edges.get(k).weight();
            weight[u][v] += original[k];
            weight[v][u] += original[k];
            carrier[u][v] = k;
            carrier[v][u] = k;
        }
        for (int u = 0; u < n; u++) {
            members.add(new ArrayList<>(List.of(u)));
        }
        this.alive = new boolean[n];
        Arrays.fill(alive, true);
        this.shown = new boolean[n];
        this.absorbed = new boolean[edges.size()];
    }

    /** Groups a and b are joined by this total weight: show it on the edge that carries it. */
    private void connect(int a, int b, int total) {
        weight[a][b] = total;
        weight[b][a] = total;
        int k = carrier[a][b];
        g.setWeight(tail[k], head[k], total);
    }

    /** Fold group `gone` into group `keep`: every edge out of `gone` now leaves `keep`. */
    private void merge(int keep, int gone) {
        int k = carrier[keep][gone];
        if (k != -1) {
            absorbed[k] = true;
            g.markEdge(tail[k], head[k], "rejected"); // inside one group now: no cut can use it
        }
        for (int x = 0; x < n; x++) {
            if (alive[x] && x != keep && x != gone && weight[gone][x] > 0) {
                if (carrier[keep][x] == -1) {
                    carrier[keep][x] = carrier[gone][x]; // the edge out of `gone` carries on as it is
                    carrier[x][keep] = carrier[gone][x];
                    weight[keep][x] = weight[gone][x];
                    weight[x][keep] = weight[gone][x];
                } else {
                    connect(keep, x, weight[keep][x] + weight[gone][x]);
                    int other = carrier[gone][x];
                    absorbed[other] = true;
                    g.markEdge(tail[other], head[other], "rejected"); // its weight now counts on the other edge
                }
            }
        }
        alive[gone] = false;
        members.get(keep).addAll(members.get(gone));
        g.markNode(gone, "rejected");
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

    /**
     * Add the groups one at a time, always the one joined most heavily to those already added. Returns
     * {second last, last, the weight joining the last one to all the others: the cut of the phase}.
     */
    private int[] phase() {
        boolean[] added = new boolean[n];
        int[] joined = new int[n]; // the weight joining each group to the groups added so far
        int remaining = 0;
        int current = -1;
        for (int u = 0; u < n; u++) {
            if (alive[u]) {
                remaining++;
                if (current == -1) {
                    current = u;
                }
            }
        }
        int before = -1;
        while (true) {
            added[current] = true;
            remaining--;
            g.markNode(current, "visited");
            if (remaining == 0) {
                break;
            }
            for (int x = 0; x < n; x++) {
                if (alive[x] && !added[x] && weight[current][x] > 0) {
                    int k = carrier[current][x];
                    g.inspect(tail[k], head[k]);
                    joined[x] += weight[current][x];
                    g.setValue(x, joined[x]);
                    shown[x] = true;
                }
            }
            int best = -1;
            for (int x = 0; x < n; x++) {
                if (alive[x] && !added[x] && (best == -1 || joined[x] > joined[best])) {
                    best = x;
                }
            }
            before = current;
            current = best;
        }
        g.markNode(before, "pivot");
        g.markNode(current, "target");
        return new int[] {before, current, joined[current]};
    }

    /** For each node, whether it is on the first side of the cut found. */
    public boolean[] onSide() {
        return onSide;
    }

    /** Return the weight of a minimum cut. */
    public int minCut() {
        int best = -1;
        List<Integer> side = new ArrayList<>();
        for (int number = 1; number < n; number++) {
            t.set("phase", number);
            if (number > 1) {
                for (int u = 0; u < n; u++) { // wipe the last phase's marks and numbers
                    if (alive[u]) {
                        g.markNode(u, "idle");
                        if (shown[u]) {
                            shown[u] = false;
                            g.clearValue(u);
                        }
                    }
                }
            }
            int[] result = phase();
            int before = result[0];
            int last = result[1];
            int cut = result[2];
            t.set("cut of the phase", cut);
            t.note("Cut of the phase: " + names(members.get(last)) + " against the rest, weight " + cut);
            if (best == -1 || cut < best) {
                best = cut;
                side = new ArrayList<>(members.get(last));
                t.set("best cut", best);
            }
            merge(before, last);
        }

        // Show the best cut on the original graph.
        onSide = new boolean[n];
        for (int u : side) {
            onSide[u] = true;
        }
        for (int u = 0; u < n; u++) {
            if (shown[u]) {
                g.clearValue(u);
            }
            g.markNode(u, onSide[u] ? "visited" : "idle");
        }
        for (int k = 0; k < original.length; k++) {
            int u = tail[k];
            int v = head[k];
            if ((int) g.weight(u, v) != original[k]) {
                g.setWeight(u, v, original[k]);
            }
            if (onSide[u] != onSide[v]) {
                g.markEdge(u, v, "target");
            } else if (absorbed[k]) {
                g.markEdge(u, v, "idle");
            }
        }
        if (n > 1) {
            t.note("The lightest cut of any phase is a minimum cut: " + names(side) + " against the rest, weight " + best);
        }
        return best;
    }

    public static void run(Json input, Tracer t) {
        new StoerWagnerMinCut(t.graph("g", input.get("graph")), t).minCut();
    }
}
