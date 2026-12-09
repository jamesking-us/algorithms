// Dijkstra's algorithm: cheapest routes from one source when no edge weight is negative.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.Arrays;

public final class Dijkstra {
    private Dijkstra() {}

    /** Return the cost of the cheapest route from source to each node (infinity if none). */
    public static double[] shortestPaths(TracedGraph g, Tracer t, int source) {
        double[] dist = new double[g.size()];
        Arrays.fill(dist, Double.POSITIVE_INFINITY);
        int[] parent = new int[g.size()];
        Arrays.fill(parent, -1);
        boolean[] done = new boolean[g.size()];
        TracedPriorityQueue frontier = t.priorityQueue("frontier", "g");

        dist[source] = 0;
        g.setValue(source, 0);
        g.markNode(source, "frontier");
        frontier.push(source, 0);

        while (!frontier.isEmpty()) {
            int u = frontier.pop();
            if (done[u]) {
                continue; // a stale entry: u was settled earlier by a cheaper route
            }
            done[u] = true;
            g.markNode(u, "active");
            for (int v : g.neighbors(u)) {
                double candidate = dist[u] + g.weight(u, v);
                if (candidate < dist[v]) {
                    if (parent[v] != -1) {
                        g.markEdge(parent[v], v, "idle");
                    }
                    dist[v] = candidate;
                    parent[v] = u;
                    g.setValue(v, candidate);
                    g.markEdge(u, v, "tree");
                    g.markNode(v, "frontier");
                    frontier.push(v, candidate);
                }
            }
            g.markNode(u, "done");
        }
        return dist;
    }

    public static void run(Json input, Tracer t) {
        shortestPaths(t.graph("g", input.get("graph")), t, input.get("source").asInt());
    }
}
