// Karger's randomised minimum cut: contract random edges until two groups of nodes remain, and keep the
// lightest cut found over many independent runs.
package topics.graphs;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedGraph;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.List;

public final class KargerMinCut {
    private KargerMinCut() {}

    /** The total weight of the edges with one end on each side. */
    static int cutWeight(List<TracedGraph.Edge> edges, boolean[] side) {
        int total = 0;
        for (TracedGraph.Edge e : edges) {
            if (side[e.u()] != side[e.v()]) {
                total += (int) e.weight();
            }
        }
        return total;
    }

    /** The lightest cut, by trying every way to split the nodes in two (node 0 stays on the first side). */
    static int trueMinimum(TracedGraph g) {
        int n = g.size();
        int best = -1;
        for (int mask = 1; mask < 1 << (n - 1); mask++) {
            boolean[] side = new boolean[n];
            for (int u = 1; u < n; u++) {
                side[u] = ((mask >> (u - 1)) & 1) == 1;
            }
            int weight = cutWeight(g.edges(), side);
            if (best == -1 || weight < best) {
                best = weight;
            }
        }
        return best;
    }

    /**
     * One run: while more than two groups remain, pick an edge between two groups at random, with probability
     * in proportion to its weight, and merge its groups. Returns the group of each node at the end.
     */
    static int[] contract(TracedGraph g, Prng prng, Tracer t) {
        List<TracedGraph.Edge> edges = g.edges();
        int n = g.size();
        int[] group = new int[n]; // every node starts as a group of its own
        for (int u = 0; u < n; u++) {
            group[u] = u;
        }
        boolean[] inside = new boolean[edges.size()]; // whether the edge now joins two nodes of one group
        int groups = n;
        while (groups > 2) {
            int total = 0;
            for (TracedGraph.Edge e : edges) {
                if (group[e.u()] != group[e.v()]) {
                    total += (int) e.weight();
                }
            }
            if (total == 0) {
                break; // the graph is not connected: the groups left are already cut apart by nothing
            }
            int pick = prng.nextInt(total); // a point along the crossing edges laid end to end
            int chosen = -1;
            for (int k = 0; k < edges.size(); k++) {
                TracedGraph.Edge e = edges.get(k);
                if (group[e.u()] != group[e.v()]) {
                    if (pick < (int) e.weight()) {
                        chosen = k;
                        break;
                    }
                    pick -= (int) e.weight();
                }
            }
            int u = edges.get(chosen).u();
            int v = edges.get(chosen).v();
            int keep = group[u];
            int gone = group[v];
            g.markEdge(u, v, "tree");
            inside[chosen] = true;
            for (int x = 0; x < n; x++) {
                if (group[x] == gone) {
                    group[x] = keep;
                }
            }
            groups--;
            t.set("groups", groups);
            for (int k = 0; k < edges.size(); k++) {
                TracedGraph.Edge e = edges.get(k);
                if (!inside[k] && group[e.u()] == group[e.v()]) {
                    inside[k] = true;
                    g.markEdge(e.u(), e.v(), "rejected"); // a loop on the merged group: it can never be cut
                }
            }
        }
        return group;
    }

    /** Colour the two groups and the edges between them. */
    static void showCut(TracedGraph g, int[] group) {
        for (int u = 0; u < g.size(); u++) {
            g.markNode(u, group[u] == group[0] ? "active" : "done");
        }
        for (TracedGraph.Edge e : g.edges()) {
            if (group[e.u()] != group[e.v()]) {
                g.markEdge(e.u(), e.v(), "target");
            }
        }
    }

    static void clear(TracedGraph g) {
        for (int u = 0; u < g.size(); u++) {
            g.markNode(u, "idle");
        }
        for (TracedGraph.Edge e : g.edges()) {
            g.markEdge(e.u(), e.v(), "idle");
        }
    }

    /** Return the lightest cut found in `runs` runs. The first `shown` runs are traced step by step. */
    static int karger(TracedGraph g, int runs, int shown, Prng prng, Tracer t) {
        int n = g.size();
        int minimum = trueMinimum(g);
        TracedPlot chart = t.plot("cuts", List.of("cut found", "best so far"), "run", "cut weight",
                new PlotOptions().steps("best so far"));
        chart.reference("minimum cut", minimum);
        int best = -1;
        int[] bestGroup = new int[0];
        int hits = 0;
        for (int run = 1; run <= runs; run++) {
            boolean quiet = run > shown;
            if (run == shown + 1) {
                t.note("Skipping ahead: the other " + (runs - shown) + " runs are shown only on the chart");
            }
            if (quiet) {
                t.pause();
            }
            t.set("run", run);
            if (run > 1) {
                clear(g);
            }
            int[] group = contract(g, prng, t);
            boolean[] side = new boolean[n];
            for (int u = 0; u < n; u++) {
                side[u] = group[u] == group[0];
            }
            int cut = cutWeight(g.edges(), side);
            showCut(g, group);
            t.resume();
            if (!quiet) {
                t.note("Run " + run + ": two groups remain, and the edges between them weigh " + cut);
            }
            if (cut == minimum) {
                hits++;
            }
            if (best == -1 || cut < best) {
                best = cut;
                bestGroup = group;
            }
            chart.add("cut found", run, cut);
            chart.add("best so far", run, best);
        }
        if (runs > shown) {
            clear(g);
            showCut(g, bestGroup);
        }
        t.set("best cut", best);
        t.set("runs that found the minimum", hits);
        int pairs = n * (n - 1) / 2;
        t.note(hits + " of " + runs + " runs found a cut of weight " + minimum + ", the minimum. For " + n
                + " nodes the theory promises at least 1 run in " + pairs + ": " + pairs
                + " runs all miss with probability below 1/e, and " + pairs + " times ln n runs below 1/n");
        return best;
    }

    public static void run(Json input, Tracer t) {
        t.legend("tree", "Contracted");
        t.legend("rejected", "Inside a group");
        t.legend("target", "Cut edge");
        t.legend("active", "Side of the first node");
        t.legend("done", "Other side");
        TracedGraph g = t.graph("g", input.get("graph"));
        karger(g, input.get("runs").asInt(), input.get("shown").asInt(), new Prng(input.get("seed").asLong()), t);
    }
}
