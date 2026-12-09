// Floyd-Warshall: shortest distances between every pair of nodes, allowing one more stopover at a time.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class FloydWarshall {
    private FloydWarshall() {}

    /** Return the length of a shortest route from each node to each node (null if there is none). */
    public static Integer[][] allPairs(TracedGraph g, Tracer t) {
        int n = g.size();
        List<String> labels = new ArrayList<>();
        for (int u = 0; u < n; u++) {
            labels.add(g.label(u));
        }
        TracedGrid dist = t.table("dist", labels, labels); // row: from, column: to
        boolean[][] known = new boolean[n][n]; // known[i][j]: some route from i to j has been found

        for (int u = 0; u < n; u++) {
            for (int v = 0; v < n; v++) {
                if (u == v) {
                    known[u][u] = true;
                    dist.set(u, u, 0);
                } else {
                    dist.setText(u, v, "∞"); // no route known yet
                }
            }
        }
        for (TracedGraph.Edge edge : g.edges()) {
            shorten(dist, known, edge.u(), edge.v(), (int) edge.weight());
            if (!g.directed()) {
                shorten(dist, known, edge.v(), edge.u(), (int) edge.weight());
            }
        }

        for (int k = 0; k < n; k++) {
            g.markNode(k, "active"); // from now on routes may also pass through k
            for (int i = 0; i < n; i++) {
                if (i == k || !known[i][k]) {
                    continue; // no route from i to k, so none from i through k
                }
                int toK = dist.get(i, k);
                for (int j = 0; j < n; j++) {
                    if (j == k || !known[k][j]) {
                        continue;
                    }
                    int fromK = dist.get(k, j);
                    shorten(dist, known, i, j, toK + fromK);
                }
            }
            g.markNode(k, "visited");
        }

        Integer[][] result = new Integer[n][n];
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                result[i][j] = known[i][j] ? dist.value(i, j) : null;
            }
        }
        return result;
    }

    /** Record a route from i to j of this length if it beats the best one known. */
    private static void shorten(TracedGrid dist, boolean[][] known, int i, int j, int length) {
        if (!known[i][j] || length < dist.value(i, j)) {
            known[i][j] = true;
            dist.set(i, j, length);
        }
    }

    public static void run(Json input, Tracer t) {
        allPairs(t.graph("g", input.get("graph")), t);
    }
}
