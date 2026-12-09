// Bellman-Ford: cheapest routes from one source when edge weights may be negative.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.Arrays;

public final class BellmanFord {
    private BellmanFord() {}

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

        dist[source] = 0;
        g.setValue(source, 0);
        g.markNode(source, "frontier");

        for (int number = 1; number <= n; number++) {
            t.set("pass", number);
            boolean improved = false;
            for (TracedGraph.Edge edge : g.edges()) {
                int u = edge.u();
                int v = edge.v();
                g.inspect(u, v);
                if (dist[u] + edge.weight() < dist[v]) {
                    if (number == n) {
                        // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
                        parent[v] = u;
                        markNegativeCycle(g, v, parent);
                        t.note("Negative cycle: every trip round it lowers the cost, so no cheapest route exists");
                        return null;
                    }
                    if (dist[v] == Double.POSITIVE_INFINITY) {
                        g.markNode(v, "frontier");
                    }
                    if (parent[v] != u) {
                        if (parent[v] != -1) {
                            g.markEdge(parent[v], v, "idle");
                        }
                        g.markEdge(u, v, "tree");
                        parent[v] = u;
                    }
                    dist[v] = dist[u] + edge.weight();
                    g.setValue(v, dist[v]);
                    improved = true;
                }
            }
            if (!improved) {
                break; // a whole pass changed nothing, so no later pass can either
            }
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
