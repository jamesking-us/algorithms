// k-core decomposition: peel away every node with fewer than k neighbours left, for k = 1, 2, 3, ...; what survives is the k-core.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class KCoreDecomposition {
    private KCoreDecomposition() {}

    /**
     * Return the core number of every node: the largest k for which it belongs to the k-core.
     *
     * <p>The k-core is what is left of an undirected graph after nodes with fewer than k neighbours are removed,
     * again and again, until none is left.
     */
    public static int[] coreNumbers(TracedGraph g, TracedGrid cores, Tracer t) {
        int n = g.size();
        int[] degree = new int[n];
        for (TracedGraph.Edge e : g.edges()) {
            degree[e.u()] += 1;
            degree[e.v()] += 1;
        }
        for (int u = 0; u < n; u++) {
            g.setValue(u, degree[u]);
        }
        boolean[] removed = new boolean[n];
        int[] core = new int[n];
        TracedQueue peel = t.queue("peel", "g");
        int remaining = n;
        int k = 0;
        while (remaining > 0) {
            k += 1;
            t.set("k", k);
            boolean[] queued = new boolean[n];
            for (int u = 0; u < n; u++) {
                if (!removed[u] && degree[u] < k) {
                    queued[u] = true;
                    g.markNode(u, "frontier");
                    peel.push(u);
                }
            }
            while (!peel.isEmpty()) {
                int u = peel.pop();
                removed[u] = true;
                remaining -= 1;
                core[u] = k - 1; // u survived into the (k-1)-core but not into the k-core
                cores.set(0, u, core[u]);
                g.clearValue(u);
                g.markNode(u, "visited");
                for (int v : g.neighbors(u)) {
                    if (!removed[v]) {
                        g.markEdge(u, v, "rejected");
                        degree[v] -= 1;
                        g.setValue(v, degree[v]);
                        if (degree[v] < k && !queued[v]) {
                            queued[v] = true;
                            g.markNode(v, "frontier");
                            peel.push(v);
                        }
                    }
                }
            }
        }

        int innermost = 0;
        for (int u = 0; u < n; u++) {
            innermost = Math.max(innermost, core[u]);
        }
        t.note("The innermost core is the " + innermost + "-core: every node in it has at least " + innermost
                + " neighbours in it");
        for (int u = 0; u < n; u++) {
            if (core[u] == innermost) {
                g.markNode(u, "target");
            }
        }
        for (TracedGraph.Edge e : g.edges()) {
            if (core[e.u()] == innermost && core[e.v()] == innermost) {
                g.markEdge(e.u(), e.v(), "target");
            }
        }
        return core;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "To peel");
        t.legend("visited", "Peeled");
        t.legend("rejected", "Removed");
        t.legend("target", "Innermost core");
        TracedGraph g = t.graph("g", input.get("graph"));
        List<String> labels = new ArrayList<>();
        for (int u = 0; u < g.size(); u++) {
            labels.add(g.label(u));
        }
        TracedGrid cores = t.table("cores", List.of("core"), labels);
        coreNumbers(g, cores, t);
    }
}
