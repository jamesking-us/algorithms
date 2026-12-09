// Kruskal's algorithm: build a minimum spanning tree from the cheapest edges that close no cycle.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public final class Kruskal {
    private Kruskal() {}

    /** Return the edges of a minimum spanning forest, in the order they were chosen. */
    public static List<TracedGraph.Edge> spanningForest(TracedGraph g, Tracer t) {
        List<TracedGraph.Edge> edges = g.edges();
        List<Integer> byWeight = new ArrayList<>();
        for (int k = 0; k < edges.size(); k++) {
            byWeight.add(k);
        }
        Comparator<Integer> weight = Comparator.comparingDouble(k -> edges.get(k).weight());
        byWeight.sort(weight.thenComparing(Comparator.naturalOrder())); // ties keep input order
        int[] leader = new int[g.size()]; // union-find: follow leader[] upwards to reach a tree's root
        int[] size = new int[g.size()];
        for (int x = 0; x < g.size(); x++) {
            leader[x] = x;
            size[x] = 1;
        }
        List<TracedGraph.Edge> chosen = new ArrayList<>();
        double total = 0;

        for (int k : byWeight) {
            TracedGraph.Edge edge = edges.get(k);
            int u = edge.u();
            int v = edge.v();
            g.inspect(u, v);
            int rootU = find(leader, u);
            int rootV = find(leader, v);
            if (rootU == rootV) {
                g.markEdge(u, v, "rejected"); // u and v are already joined: this edge would close a cycle
                continue;
            }
            union(leader, size, rootU, rootV);
            chosen.add(edge);
            g.markEdge(u, v, "tree");
            total += edge.weight();
            t.set("total weight", total);
        }
        return chosen;
    }

    /** Return the root of x's tree, pointing everything on the way straight at it. */
    private static int find(int[] leader, int x) {
        if (leader[x] != x) {
            leader[x] = find(leader, leader[x]);
        }
        return leader[x];
    }

    /** Join the trees rooted at a and b, hanging the smaller under the larger. */
    private static void union(int[] leader, int[] size, int a, int b) {
        if (size[a] < size[b]) {
            int smaller = a;
            a = b;
            b = smaller;
        }
        leader[b] = a;
        size[a] += size[b];
    }

    public static void run(Json input, Tracer t) {
        spanningForest(t.graph("g", input.get("graph")), t);
    }
}
