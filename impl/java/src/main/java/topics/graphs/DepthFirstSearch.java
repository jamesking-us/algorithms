// Depth-first search: follow one route as far as it goes, then back up and try the next.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedList;
import algoviz.Tracer;

public final class DepthFirstSearch {
    private DepthFirstSearch() {}

    /** Return the nodes that can be reached from source, in the order they were discovered. */
    public static int[] search(TracedGraph g, Tracer t, int source) {
        boolean[] visited = new boolean[g.size()];
        TracedList order = t.list("order", "g");
        visit(g, t, source, visited, order);
        return order.toArray();
    }

    private static void visit(TracedGraph g, Tracer t, int u, boolean[] visited, TracedList order) {
        t.enter("visit", "node", g.label(u));
        visited[u] = true;
        order.append(u);
        g.setValue(u, order.size());
        g.markNode(u, "active");
        for (int v : g.neighbors(u)) {
            if (!visited[v]) {
                g.markEdge(u, v, "tree");
                visit(g, t, v, visited, order);
            }
        }
        g.markNode(u, "visited");
        t.exit();
    }

    public static void run(Json input, Tracer t) {
        search(t.graph("g", input.get("graph")), t, input.get("source").asInt());
    }
}
