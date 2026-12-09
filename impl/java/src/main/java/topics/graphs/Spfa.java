// Shortest Path Faster Algorithm: Bellman-Ford that relaxes only the edges out of nodes whose cost just went down.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Spfa {
    private Spfa() {}

    /**
     * Return the cost of the cheapest route from source to each node (infinity if none),
     * or null if a negative cycle can be reached from source.
     */
    public static double[] shortestPaths(TracedGraph g, Tracer t, int source) {
        int n = g.size();
        double[] dist = new double[n];
        Arrays.fill(dist, Double.POSITIVE_INFINITY);
        int[] parent = new int[n];
        Arrays.fill(parent, -1);
        int[] edgesOnRoute = new int[n]; // how many edges the route that set each cost has
        List<String> labels = new ArrayList<>();
        for (int u = 0; u < n; u++) {
            labels.add(g.label(u));
        }
        TracedGrid hops = t.table("hops", List.of("edges"), labels);
        TracedQueue queue = t.queue("queue", "g");
        boolean[] waiting = new boolean[n]; // whether the node is in the queue

        dist[source] = 0;
        g.setValue(source, 0);
        hops.set(0, source, 0);
        g.markNode(source, "frontier");
        queue.push(source);
        waiting[source] = true;
        int relaxations = 0;

        while (!queue.isEmpty()) {
            int u = queue.pop();
            waiting[u] = false;
            g.markNode(u, "active");
            for (int v : g.neighbors(u)) {
                double weight = g.weight(u, v);
                if (dist[u] + weight < dist[v]) {
                    if (parent[v] != u) {
                        if (parent[v] != -1) {
                            g.markEdge(parent[v], v, "idle");
                        }
                        g.markEdge(u, v, "tree");
                        parent[v] = u;
                    }
                    dist[v] = dist[u] + weight;
                    g.setValue(v, dist[v]);
                    edgesOnRoute[v] = edgesOnRoute[u] + 1;
                    hops.set(0, v, edgesOnRoute[v]);
                    relaxations++;
                    t.set("relaxations", relaxations);
                    if (edgesOnRoute[v] >= n) {
                        // A route with n edges visits some node twice, and going round that cycle made it cheaper.
                        markNegativeCycle(g, v, parent);
                        t.note("Negative cycle: a route of as many edges as there are nodes got cheaper by going round a loop");
                        return null;
                    }
                    if (!waiting[v]) {
                        queue.push(v);
                        waiting[v] = true;
                        g.markNode(v, "frontier");
                    }
                }
            }
            g.markNode(u, "visited");
        }

        for (int v = 0; v < n; v++) {
            if (dist[v] < Double.POSITIVE_INFINITY) {
                g.markNode(v, "done");
            }
        }
        return dist;
    }

    /** Walk back from v along the edges that set each cost; after n steps the walk is inside the cycle. */
    private static void markNegativeCycle(TracedGraph g, int v, int[] parent) {
        int start = v;
        for (int step = 0; step < g.size(); step++) {
            start = parent[start];
        }
        int node = start;
        do {
            g.markNode(node, "path");
            g.markEdge(parent[node], node, "path");
            node = parent[node];
        } while (node != start);
    }

    public static void run(Json input, Tracer t) {
        shortestPaths(t.graph("g", input.get("graph")), t, input.get("source").asInt());
    }
}
