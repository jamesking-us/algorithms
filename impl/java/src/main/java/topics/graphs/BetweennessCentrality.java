// Brandes' algorithm: how often each node lies on the shortest paths between two others, from one breadth-first search per node.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class BetweennessCentrality {
    private BetweennessCentrality() {}

    private static final int DISTANCE = 0, PATHS = 1, DEPENDENCY = 2; // the rows of the table

    /**
     * Return the betweenness centrality of every node of an unweighted, undirected graph.
     *
     * <p>The search from each source is shown step by step for the first {@code shown} sources; for the others only
     * the totals are.
     */
    public static double[] betweenness(TracedGraph g, TracedGrid counts, Tracer t, int shown) {
        int n = g.size();
        double[] centrality = new double[n];
        for (int v = 0; v < n; v++) {
            g.setValue(v, 0);
        }
        TracedQueue queue = t.queue("queue", "g");
        TracedStack order = t.stack("order", "g");
        for (int s = 0; s < n; s++) {
            if (s == shown) {
                t.note("The other sources work the same way. From here on only the totals are shown");
                for (int v = 0; v < n; v++) {
                    for (int row : new int[] {DISTANCE, PATHS, DEPENDENCY}) {
                        counts.clear(row, v);
                    }
                }
            }
            t.set("source", g.label(s));
            if (s >= shown) {
                t.pause();
            }
            double[] dependency = singleSource(g, counts, queue, order, s);
            if (s >= shown) {
                t.resume();
            }
            for (int v = 0; v < n; v++) {
                if (v != s && dependency[v] > 0) {
                    centrality[v] += dependency[v];
                    g.setValue(v, centrality[v]);
                }
            }
        }
        // Each pair u, v was counted twice: once from u and once from v.
        for (int v = 0; v < n; v++) {
            centrality[v] /= 2;
            g.setValue(v, centrality[v]);
        }
        t.note("Every pair was counted from both ends, so each total is halved");
        double highest = 0.0;
        for (int v = 0; v < n; v++) {
            highest = Math.max(highest, centrality[v]);
        }
        for (int v = 0; v < n; v++) {
            if (highest > 0 && centrality[v] == highest) {
                g.markNode(v, "target");
            }
        }
        return centrality;
    }

    /** Breadth-first search from s, then the dependency of s on every node, farthest nodes first. */
    static double[] singleSource(TracedGraph g, TracedGrid counts, TracedQueue queue, TracedStack order, int s) {
        int n = g.size();
        int[] distance = new int[n];
        Arrays.fill(distance, -1);
        int[] paths = new int[n]; // the number of shortest paths from s
        double[] dependency = new double[n];
        List<List<Integer>> before = new ArrayList<>(); // the nodes just before each node on its shortest paths from s
        for (int v = 0; v < n; v++) {
            before.add(new ArrayList<>());
            counts.clear(DISTANCE, v);
            counts.set(PATHS, v, 0);
            counts.setReal(DEPENDENCY, v, 0.0);
        }

        g.markNode(s, "pivot");
        distance[s] = 0;
        paths[s] = 1;
        counts.set(DISTANCE, s, 0);
        counts.set(PATHS, s, 1);
        queue.push(s);
        while (!queue.isEmpty()) {
            int v = queue.pop();
            order.push(v);
            if (v != s) {
                g.markNode(v, "visited");
            }
            for (int w : g.neighbors(v)) {
                if (distance[w] < 0) {
                    distance[w] = distance[v] + 1;
                    counts.set(DISTANCE, w, distance[w]);
                    g.markNode(w, "frontier");
                    queue.push(w);
                }
                if (distance[w] == distance[v] + 1) {
                    paths[w] += paths[v]; // every shortest path to v, extended by the edge to w
                    counts.set(PATHS, w, paths[w]);
                    before.get(w).add(v);
                    g.markEdge(v, w, "tree");
                }
            }
        }

        // Farthest first: when w leaves the stack, everything after it on a shortest path has been counted.
        while (!order.isEmpty()) {
            int w = order.pop();
            counts.setReal(DEPENDENCY, w, dependency[w]);
            for (int v : before.get(w)) {
                dependency[v] += (double) paths[v] / paths[w] * (1.0 + dependency[w]);
            }
            if (w != s) {
                g.markNode(w, "done");
            }
        }

        for (int v = 0; v < n; v++) {
            g.markNode(v, "idle");
            for (int w : before.get(v)) {
                g.markEdge(w, v, "idle");
            }
        }
        return dependency;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Source");
        t.legend("target", "Most central");
        TracedGraph g = t.graph("g", input.get("graph"));
        List<String> labels = new ArrayList<>();
        for (int v = 0; v < g.size(); v++) {
            labels.add(g.label(v));
        }
        TracedGrid counts = t.table("counts", List.of("distance", "paths", "dependency"), labels);
        betweenness(g, counts, t, input.get("shown").asInt());
    }
}
