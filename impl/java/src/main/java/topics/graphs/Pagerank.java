// PageRank: a page is important if important pages link to it. Repeat the sharing-out until the ranks settle.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Pagerank {
    private static final double DAMPING = 0.85; // the share of a page's rank that follows its links; the rest is spread over all pages
    private static final double TOLERANCE = 0.001; // stop when a round changes the ranks by less than this in total
    private static final int MAX_ROUNDS = 100;

    private Pagerank() {}

    /** Return the rank of every page. The ranks are positive and add up to 1. */
    public static double[] pagerank(TracedGraph g, Tracer t) {
        int n = g.size();
        List<List<Integer>> links = new ArrayList<>(); // the pages each page links to
        for (int u = 0; u < n; u++) {
            links.add(new ArrayList<>());
        }
        for (TracedGraph.Edge edge : g.edges()) {
            links.get(edge.u()).add(edge.v());
        }
        for (int u = 0; u < n; u++) {
            if (links.get(u).isEmpty()) {
                t.note(g.label(u) + " links to nothing. Its rank is shared among all pages, as if it linked to every one");
            }
        }

        double[] rank = new double[n];
        for (int u = 0; u < n; u++) {
            rank[u] = 1.0 / n;
            g.setValue(u, rank[u]);
        }
        TracedPlot chart = t.plot("change", List.of("total change"), "round", "total change");
        t.set("tolerance", TOLERANCE);
        int rounds = 0;
        double change = 1.0;
        while (change >= TOLERANCE && rounds < MAX_ROUNDS) {
            rounds++;
            t.set("round", rounds);
            double stranded = 0.0; // rank held by pages with no links
            for (int u = 0; u < n; u++) {
                if (links.get(u).isEmpty()) {
                    stranded += rank[u];
                }
            }
            // Every page starts the round with the same small amount, whoever links to it.
            double share = (1.0 - DAMPING) / n + DAMPING * stranded / n;
            double[] newRank = new double[n];
            Arrays.fill(newRank, share);
            for (int u = 0; u < n; u++) {
                if (!links.get(u).isEmpty()) {
                    double gift = DAMPING * rank[u] / links.get(u).size();
                    for (int v : links.get(u)) {
                        if (rounds == 1) {
                            g.inspect(u, v);
                        }
                        newRank[v] += gift;
                    }
                }
            }

            change = 0.0;
            for (int u = 0; u < n; u++) {
                change += Math.abs(newRank[u] - rank[u]);
                rank[u] = newRank[u];
                g.setValue(u, rank[u]);
            }
            chart.add("total change", rounds, change);
        }

        if (change < TOLERANCE) {
            t.note("The last round moved less than the tolerance in total: the ranks have settled after " + rounds
                    + " rounds");
        }
        return rank;
    }

    public static void run(Json input, Tracer t) {
        pagerank(t.graph("g", input.get("graph")), t);
    }
}
