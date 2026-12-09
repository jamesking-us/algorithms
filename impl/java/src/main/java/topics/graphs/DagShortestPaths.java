// Shortest paths in a DAG: put the nodes in topological order, then relax every edge once, in that order.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedList;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.Arrays;

public final class DagShortestPaths {
    private DagShortestPaths() {}

    /** Kahn's algorithm: return the nodes in an order where every edge points forward. */
    static int[] topologicalOrder(TracedGraph g, Tracer t) {
        int[] indegree = new int[g.size()];
        for (TracedGraph.Edge e : g.edges()) {
            indegree[e.v()] += 1;
        }
        TracedQueue ready = t.queue("ready", "g");
        TracedList order = t.list("order", "g");
        for (int u = 0; u < g.size(); u++) {
            if (indegree[u] == 0) {
                ready.push(u);
            }
        }
        while (!ready.isEmpty()) {
            int u = ready.pop();
            order.append(u);
            g.markNode(u, "visited");
            for (int v : g.neighbors(u)) {
                indegree[v] -= 1;
                if (indegree[v] == 0) {
                    ready.push(v);
                }
            }
        }
        return order.toArray();
    }

    /**
     * Return the cost of the cheapest route from source to each node (infinity if none).
     *
     * <p>With {@code longest}, return the cost of the dearest route instead (minus infinity if none). Edge weights
     * may be negative; the graph must have no cycle.
     */
    public static double[] shortestPaths(TracedGraph g, Tracer t, int source, boolean longest) {
        int[] order = topologicalOrder(g, t);
        if (longest) {
            t.note("Every edge points forward in this order. One pass keeps the larger candidate at each node: the longest routes");
        } else {
            t.note("Every edge points forward in this order, so one pass relaxes each edge after its tail is final");
        }
        double unreached = longest ? Double.NEGATIVE_INFINITY : Double.POSITIVE_INFINITY;
        double[] dist = new double[g.size()];
        Arrays.fill(dist, unreached);
        int[] parent = new int[g.size()];
        Arrays.fill(parent, -1);
        dist[source] = 0;
        g.setValue(source, 0);

        for (int u : order) {
            if (dist[u] == unreached) {
                g.markNode(u, "rejected"); // no route from the source reaches u
                continue;
            }
            g.markNode(u, "active");
            for (int v : g.neighbors(u)) {
                double candidate = dist[u] + g.weight(u, v);
                boolean better = longest ? candidate > dist[v] : candidate < dist[v];
                if (better) {
                    if (parent[v] != -1) {
                        g.markEdge(parent[v], v, "idle");
                    }
                    dist[v] = candidate;
                    parent[v] = u;
                    g.setValue(v, candidate);
                    g.markEdge(u, v, "tree");
                }
            }
            g.markNode(u, "done");
        }
        return dist;
    }

    public static void run(Json input, Tracer t) {
        TracedGraph g = t.graph("g", input.get("graph"));
        shortestPaths(g, t, input.get("source").asInt(), input.get("longest").asBoolean());
    }
}
