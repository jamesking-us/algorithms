// Strongly connected components (Kosaraju's algorithm): two depth-first passes.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class StronglyConnectedComponents {
    private StronglyConnectedComponents() {}

    /** Return the component number of each node. Components are numbered from 1 as they are found. */
    public static int[] label(TracedGraph g, Tracer t) {
        List<List<Integer>> incoming = new ArrayList<>(); // the graph with every edge reversed
        for (int u = 0; u < g.size(); u++) {
            incoming.add(new ArrayList<>());
        }
        for (TracedGraph.Edge edge : g.edges()) {
            incoming.get(edge.v()).add(edge.u());
        }
        TracedStack finished = t.stack("finished", "g");

        t.set("pass", 1);
        boolean[] visited = new boolean[g.size()];
        for (int start = 0; start < g.size(); start++) {
            if (!visited[start]) {
                explore(g, t, start, visited, finished);
            }
        }

        t.set("pass", 2);
        int[] component = new int[g.size()]; // 0 means not assigned yet
        int count = 0;
        while (!finished.isEmpty()) {
            int root = finished.pop();
            if (component[root] == 0) {
                count++;
                t.set("components", count);
                collect(g, t, root, count, incoming, component);
            }
        }
        return component;
    }

    /** First pass: ordinary depth-first search that stacks each node at the moment it finishes. */
    private static void explore(TracedGraph g, Tracer t, int u, boolean[] visited, TracedStack finished) {
        t.enter("explore", "node", g.label(u));
        visited[u] = true;
        g.markNode(u, "active");
        for (int v : g.neighbors(u)) {
            if (!visited[v]) {
                explore(g, t, v, visited, finished);
            }
        }
        g.markNode(u, "visited");
        finished.push(u);
        t.exit();
    }

    /** Second pass: walk edges backwards from u, gathering every unassigned node that can reach it. */
    private static void collect(
            TracedGraph g, Tracer t, int u, int number, List<List<Integer>> incoming, int[] component) {
        t.enter("collect", "node", g.label(u));
        component[u] = number;
        g.setValue(u, number);
        g.markNode(u, "done");
        for (int p : incoming.get(u)) {
            g.inspect(p, u);
            if (component[p] == 0) {
                g.markEdge(p, u, "tree");
                collect(g, t, p, number, incoming, component);
            } else if (component[p] != number) {
                g.markEdge(p, u, "rejected"); // p is in an earlier component: this edge runs between two
            }
        }
        t.exit();
    }

    public static void run(Json input, Tracer t) {
        label(t.graph("g", input.get("graph")), t);
    }
}
