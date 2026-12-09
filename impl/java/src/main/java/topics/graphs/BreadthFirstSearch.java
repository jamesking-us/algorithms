// Breadth-first search: visit nodes in order of their distance from the source.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.Arrays;

public final class BreadthFirstSearch {
    private BreadthFirstSearch() {}

    /** Return the number of edges on a shortest path from source to each node (-1 if none). */
    public static int[] search(TracedGraph g, Tracer t, int source) {
        int[] dist = new int[g.size()];
        Arrays.fill(dist, -1);
        TracedQueue queue = t.queue("queue", "g");

        dist[source] = 0;
        g.setValue(source, 0);
        g.markNode(source, "frontier");
        queue.push(source);

        while (!queue.isEmpty()) {
            int u = queue.pop();
            g.markNode(u, "active");
            for (int v : g.neighbors(u)) {
                if (dist[v] == -1) {
                    dist[v] = dist[u] + 1;
                    g.setValue(v, dist[v]);
                    g.markEdge(u, v, "tree");
                    g.markNode(v, "frontier");
                    queue.push(v);
                }
            }
            g.markNode(u, "visited");
        }
        return dist;
    }

    public static void run(Json input, Tracer t) {
        search(t.graph("g", input.get("graph")), t, input.get("source").asInt());
    }
}
