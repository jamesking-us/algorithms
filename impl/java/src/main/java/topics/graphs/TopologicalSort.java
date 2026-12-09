// Topological sort (Kahn's algorithm): order the nodes so that every edge points forward.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedList;
import algoviz.TracedQueue;
import algoviz.Tracer;

public final class TopologicalSort {
    private TopologicalSort() {}

    /** Return every node in an order that respects the edges, or fewer nodes if there is a cycle. */
    public static int[] sort(TracedGraph g, Tracer t) {
        int[] indegree = new int[g.size()];
        for (TracedGraph.Edge edge : g.edges()) {
            indegree[edge.v()]++;
        }
        TracedQueue ready = t.queue("ready", "g");
        TracedList order = t.list("order", "g");

        for (int u = 0; u < g.size(); u++) {
            g.setValue(u, indegree[u]);
            if (indegree[u] == 0) {
                g.markNode(u, "frontier");
                ready.push(u);
            }
        }

        while (!ready.isEmpty()) {
            int u = ready.pop();
            g.markNode(u, "active");
            order.append(u);
            for (int v : g.neighbors(u)) {
                indegree[v]--;
                g.setValue(v, indegree[v]);
                if (indegree[v] == 0) {
                    g.markNode(v, "frontier");
                    ready.push(v);
                }
            }
            g.markNode(u, "done");
        }

        if (order.size() < g.size()) {
            for (int u = 0; u < g.size(); u++) {
                if (indegree[u] > 0) {
                    g.markNode(u, "rejected");
                }
            }
            t.note("The nodes that are left wait on each other in a cycle: no order exists");
        }
        return order.toArray();
    }

    public static void run(Json input, Tracer t) {
        sort(t.graph("g", input.get("graph")), t);
    }
}
