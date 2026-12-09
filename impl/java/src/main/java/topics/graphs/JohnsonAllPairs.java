// Johnson's algorithm: all-pairs shortest paths on a sparse graph, by making every weight non-negative and
// running Dijkstra from each node.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class JohnsonAllPairs {
    private static final int W = 0; // the two rows of the weights table
    private static final int NEW_W = 1;

    private JohnsonAllPairs() {}

    /**
     * Bellman-Ford from the new node q: return h, the cost of the cheapest route from q to each node.
     * Returns null if the graph has a negative cycle. q reaches every node, so every h is known.
     */
    private static int[] potentials(TracedGraph g, Tracer t, int q) {
        int n = g.size();
        int[] h = new int[n];
        boolean[] reached = new boolean[n];
        int[] parent = new int[n];
        Arrays.fill(parent, -1);
        reached[q] = true;
        g.setValue(q, 0);
        g.markNode(q, "active");

        for (int number = 1; number <= n; number++) {
            t.set("pass", number);
            boolean improved = false;
            for (TracedGraph.Edge edge : g.edges()) {
                int u = edge.u();
                int v = edge.v();
                int weight = (int) edge.weight();
                g.inspect(u, v);
                if (reached[u] && (!reached[v] || h[u] + weight < h[v])) {
                    parent[v] = u;
                    if (number == n) {
                        // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
                        markNegativeCycle(g, v, parent);
                        t.note("Negative cycle: every trip round it lowers the cost, so shortest paths do not exist");
                        return null;
                    }
                    reached[v] = true;
                    h[v] = h[u] + weight;
                    g.setValue(v, h[v]);
                    improved = true;
                }
            }
            if (!improved) {
                break; // a whole pass changed nothing, so no later pass can either
            }
        }
        g.markNode(q, "rejected"); // q has done its work
        return h;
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

    /**
     * Return the cost of the cheapest route from source to each node, or -1 where there is none.
     * No weight may be negative.
     */
    private static int[] dijkstra(TracedGraph g, TracedPriorityQueue frontier, int source) {
        int[] dist = new int[g.size()];
        Arrays.fill(dist, -1);
        boolean[] done = new boolean[g.size()];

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
                int candidate = dist[u] + (int) g.weight(u, v);
                if (dist[v] == -1 || candidate < dist[v]) {
                    dist[v] = candidate;
                    g.setValue(v, candidate);
                    g.markNode(v, "frontier");
                    frontier.push(v, candidate);
                }
            }
            g.markNode(u, "done");
        }
        return dist;
    }

    /**
     * Return the cost of the cheapest route from each node to each node (null where there is none).
     * The graph is a directed graph in the standard input shape; its weights may be negative.
     * Returns null if it has a negative cycle.
     */
    public static Integer[][] allPairs(Json graph, Json newNode, Tracer t) {
        List<Json> nodes = graph.get("nodes").asList();
        int n = nodes.size();
        List<int[]> edges = new ArrayList<>();
        for (Json edge : graph.get("edges").asList()) {
            edges.add(edge.asIntArray());
        }

        // 1. Add a node with an edge of weight 0 to every other node, and measure from it.
        TracedGraph g = t.graph("g", withNewNode(nodes, edges, newNode));
        int[] h = potentials(g, t, n);
        if (h == null) {
            return null;
        }

        // 2. Reweight: an edge u → v gains h(u) and loses h(v). No weight is negative afterwards.
        boolean allZero = true;
        for (int v = 0; v < n; v++) {
            allZero = allZero && h[v] == 0;
        }
        if (allZero) {
            t.note("No edge is negative, so every h is 0 and reweighting changes nothing");
        }
        List<String> names = new ArrayList<>();
        for (int[] edge : edges) {
            names.add(g.label(edge[0]) + "→" + g.label(edge[1]));
        }
        TracedGrid weights = t.table("weights", List.of("w", "w'"), names);
        List<int[]> newEdges = new ArrayList<>();
        for (int k = 0; k < edges.size(); k++) {
            int u = edges.get(k)[0];
            int v = edges.get(k)[1];
            int weight = edges.get(k)[2];
            weights.set(W, k, weight);
            weights.set(NEW_W, k, weight + h[u] - h[v]);
            newEdges.add(new int[] {u, v, weight + h[u] - h[v]});
        }
        TracedGraph reweighted = t.graph("reweighted", graphSpec(nodes, newEdges));

        // 3. Dijkstra from every node of the reweighted graph, and take the change back out of each distance.
        TracedPriorityQueue frontier = t.priorityQueue("frontier", "reweighted");
        List<String> labels = new ArrayList<>();
        for (int v = 0; v < n; v++) {
            labels.add(g.label(v));
        }
        TracedGrid dist = t.table("dist", labels, labels); // row: from, column: to
        Integer[][] result = new Integer[n][n];
        boolean[] shown = new boolean[n];
        for (int source = 0; source < n; source++) {
            t.set("source", labels.get(source));
            if (source == 1) {
                t.note("The other sources run Dijkstra in the same way: from here on only its results are shown");
            }
            if (source >= 1) {
                t.pause();
            }
            int[] reached = dijkstra(reweighted, frontier, source);
            if (source >= 1) {
                t.resume();
                for (int v = 0; v < n; v++) {
                    if (reached[v] != -1) {
                        reweighted.setValue(v, reached[v]);
                        if (!shown[v]) {
                            reweighted.markNode(v, "done");
                        }
                    } else if (shown[v]) {
                        reweighted.clearValue(v);
                        reweighted.markNode(v, "idle");
                    }
                }
            }
            if (source == 0) {
                t.note("Every route from u to v changed by the same amount, h(u) − h(v). "
                        + "Take it back out: distance = reweighted distance − h(u) + h(v)");
            }
            for (int v = 0; v < n; v++) {
                shown[v] = reached[v] != -1;
                if (reached[v] != -1) {
                    result[source][v] = reached[v] - h[source] + h[v];
                    dist.set(source, v, reached[v] - h[source] + h[v]);
                }
            }
        }
        return result;
    }

    /** The graph and one more node, which has an edge of weight 0 to every other node. */
    private static Json withNewNode(List<Json> nodes, List<int[]> edges, Json newNode) {
        int n = nodes.size();
        List<Json> allNodes = new ArrayList<>(nodes);
        allNodes.add(newNode);
        List<int[]> allEdges = new ArrayList<>();
        for (int v = 0; v < n; v++) {
            allEdges.add(new int[] {n, v, 0});
        }
        allEdges.addAll(edges);
        return graphSpec(allNodes, allEdges);
    }

    /**
     * A directed graph in the standard input shape, which is what the tracer builds graphs from.
     * It is written out as JSON text and parsed; labels must not contain quotes or backslashes.
     */
    private static Json graphSpec(List<Json> nodes, List<int[]> edges) {
        StringBuilder text = new StringBuilder("{\"directed\": true, \"nodes\": [");
        for (int k = 0; k < nodes.size(); k++) {
            Json node = nodes.get(k);
            text.append(k == 0 ? "" : ", ").append("{\"label\": \"").append(node.get("label").asString()).append('"');
            if (node.has("x") && node.has("y")) {
                text.append(", \"x\": ").append(node.get("x").asDouble());
                text.append(", \"y\": ").append(node.get("y").asDouble());
            }
            text.append('}');
        }
        text.append("], \"edges\": [");
        for (int k = 0; k < edges.size(); k++) {
            text.append(k == 0 ? "" : ", ").append(Arrays.toString(edges.get(k)));
        }
        return Json.parse(text.append("]}").toString());
    }

    public static void run(Json input, Tracer t) {
        allPairs(input.get("graph"), input.get("new_node"), t);
    }
}
