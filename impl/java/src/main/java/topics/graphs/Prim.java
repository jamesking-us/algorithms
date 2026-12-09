// Prim's algorithm: grow a minimum spanning tree outwards from one node.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.Arrays;

public final class Prim {
    private Prim() {}

    /**
     * Return each node's parent in a minimum spanning tree of start's component.
     * The tree's edges are (parent[v], v). The start node and unreachable nodes have parent -1.
     */
    public static int[] spanningTree(TracedGraph g, Tracer t, int start) {
        double[] cost = new double[g.size()]; // the cheapest known edge joining each node to the tree
        Arrays.fill(cost, Double.POSITIVE_INFINITY);
        int[] parent = new int[g.size()];
        Arrays.fill(parent, -1);
        boolean[] inTree = new boolean[g.size()];
        TracedPriorityQueue frontier = t.priorityQueue("frontier", "g");
        double total = 0;

        cost[start] = 0;
        g.setValue(start, 0);
        g.markNode(start, "frontier");
        frontier.push(start, 0);

        while (!frontier.isEmpty()) {
            int u = frontier.pop();
            if (inTree[u]) {
                continue; // a stale entry: u joined the tree earlier by a cheaper edge
            }
            inTree[u] = true;
            g.markNode(u, "active");
            if (parent[u] != -1) {
                g.markEdge(parent[u], u, "tree");
                total += cost[u];
                t.set("total weight", total);
            }
            for (int v : g.neighbors(u)) {
                double weight = g.weight(u, v);
                if (!inTree[v] && weight < cost[v]) {
                    cost[v] = weight;
                    parent[v] = u;
                    g.setValue(v, weight);
                    g.markNode(v, "frontier");
                    frontier.push(v, weight);
                }
            }
            g.markNode(u, "done");
        }
        return parent;
    }

    public static void run(Json input, Tracer t) {
        spanningTree(t.graph("g", input.get("graph")), t, input.get("start").asInt());
    }
}
