// Girvan-Newman: find communities by removing, again and again, the edge that the most shortest paths cross.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class GirvanNewman {
    private GirvanNewman() {}

    /** The split into communities with the highest modularity, and that modularity. */
    public record Result(int[] group, double modularity) {}

    /**
     * For every edge still present, the number of shortest paths between pairs of nodes that cross it.
     *
     * <p>A pair joined by several shortest paths shares its one unit equally among them. This is Brandes' method:
     * one breadth-first search per source, then a pass back from the farthest nodes.
     */
    static double[] edgeBetweenness(int n, int[][] ends, boolean[] present) {
        List<List<int[]>> adjacent = new ArrayList<>(); // (neighbour, edge number)
        for (int v = 0; v < n; v++) {
            adjacent.add(new ArrayList<>());
        }
        for (int k = 0; k < ends.length; k++) {
            if (present[k]) {
                adjacent.get(ends[k][0]).add(new int[] {ends[k][1], k});
                adjacent.get(ends[k][1]).add(new int[] {ends[k][0], k});
            }
        }
        double[] score = new double[ends.length];
        for (int s = 0; s < n; s++) {
            int[] distance = new int[n];
            Arrays.fill(distance, -1);
            long[] paths = new long[n];
            List<List<int[]>> before = new ArrayList<>();
            for (int v = 0; v < n; v++) {
                before.add(new ArrayList<>());
            }
            List<Integer> order = new ArrayList<>();
            distance[s] = 0;
            paths[s] = 1;
            List<Integer> queue = new ArrayList<>(List.of(s));
            for (int head = 0; head < queue.size(); head++) {
                int v = queue.get(head);
                order.add(v);
                for (int[] next : adjacent.get(v)) {
                    int w = next[0];
                    if (distance[w] < 0) {
                        distance[w] = distance[v] + 1;
                        queue.add(w);
                    }
                    if (distance[w] == distance[v] + 1) {
                        paths[w] += paths[v];
                        before.get(w).add(new int[] {v, next[1]});
                    }
                }
            }
            double[] dependency = new double[n];
            for (int i = order.size() - 1; i >= 0; i--) {
                int w = order.get(i);
                for (int[] previous : before.get(w)) {
                    int v = previous[0];
                    double share = (double) paths[v] / paths[w] * (1.0 + dependency[w]);
                    score[previous[1]] += share;
                    dependency[v] += share;
                }
            }
        }
        for (int k = 0; k < ends.length; k++) {
            score[k] /= 2; // every pair was counted from both ends
        }
        return score;
    }

    /** Number the connected components 0, 1, 2, ... in order of their smallest node. */
    static int[] communities(int n, int[][] ends, boolean[] present) {
        List<List<Integer>> adjacent = new ArrayList<>();
        for (int v = 0; v < n; v++) {
            adjacent.add(new ArrayList<>());
        }
        for (int k = 0; k < ends.length; k++) {
            if (present[k]) {
                adjacent.get(ends[k][0]).add(ends[k][1]);
                adjacent.get(ends[k][1]).add(ends[k][0]);
            }
        }
        int[] group = new int[n];
        Arrays.fill(group, -1);
        int count = 0;
        for (int s = 0; s < n; s++) {
            if (group[s] != -1) {
                continue;
            }
            group[s] = count;
            List<Integer> queue = new ArrayList<>(List.of(s));
            for (int head = 0; head < queue.size(); head++) {
                for (int w : adjacent.get(queue.get(head))) {
                    if (group[w] == -1) {
                        group[w] = count;
                        queue.add(w);
                    }
                }
            }
            count += 1;
        }
        return group;
    }

    /**
     * How much more the communities hold of the original edges than random wiring with the same degrees would.
     *
     * <p>Q = sum over communities c of L_c / m - (d_c / 2m)^2, where L_c counts the edges inside c and d_c adds up
     * the degrees of its nodes. Worked in whole numbers as (4m sum L_c - sum d_c^2) / 4m^2.
     */
    static double modularity(int n, int[][] ends, int[] group) {
        long m = ends.length;
        if (m == 0) {
            return 0.0;
        }
        long[] inside = new long[n];
        long[] degree = new long[n];
        for (int[] edge : ends) {
            degree[group[edge[0]]] += 1;
            degree[group[edge[1]]] += 1;
            if (group[edge[0]] == group[edge[1]]) {
                inside[group[edge[0]]] += 1;
            }
        }
        long numerator = 0;
        for (int c = 0; c < n; c++) {
            numerator += 4 * m * inside[c] - degree[c] * degree[c];
        }
        return (double) numerator / (4 * m * m);
    }

    /** Write each node's community number beside it, where it changed. */
    static void show(TracedGraph g, Tracer t, int[] shown, int[] group) {
        for (int x = 0; x < g.size(); x++) {
            if (shown[x] != group[x]) {
                shown[x] = group[x];
                g.setValue(x, group[x]);
            }
        }
        t.set("communities", Arrays.stream(group).max().orElse(-1) + 1);
    }

    /** Remove every edge in turn and return the split into communities with the highest modularity, and that modularity. */
    public static Result girvanNewman(TracedGraph g, TracedPlot chart, Tracer t) {
        int n = g.size();
        List<TracedGraph.Edge> edges = g.edges();
        int m = edges.size();
        int[][] ends = new int[m][];
        for (int k = 0; k < m; k++) {
            ends[k] = new int[] {edges.get(k).u(), edges.get(k).v()};
        }
        boolean[] present = new boolean[m];
        Arrays.fill(present, true);
        int[] shown = new int[n];
        Arrays.fill(shown, -1);
        int[] group = communities(n, ends, present);
        show(g, t, shown, group);
        double q = modularity(n, ends, group);
        t.set("modularity", q);
        chart.add("modularity", 0, q);
        double best = q;
        int[] bestGroup = group;

        for (int step = 1; step <= m; step++) {
            double[] score = edgeBetweenness(n, ends, present);
            int cut = -1;
            for (int k = 0; k < m; k++) {
                if (present[k]) {
                    int a = ends[k][0];
                    int b = ends[k][1];
                    if (score[k] != g.weight(a, b)) {
                        g.setWeight(a, b, score[k]);
                    }
                    if (cut == -1 || score[k] > score[cut] + 1e-9) {
                        cut = k; // the first edge with the highest score
                    }
                }
            }
            int u = ends[cut][0];
            int v = ends[cut][1];
            g.markEdge(u, v, "active");
            present[cut] = false;
            g.markEdge(u, v, "rejected");

            int[] split = communities(n, ends, present);
            if (!Arrays.equals(split, group)) {
                group = split;
                show(g, t, shown, group);
                q = modularity(n, ends, group);
                t.set("modularity", q);
                if (q > best + 1e-9) {
                    best = q;
                    bestGroup = group;
                }
            }
            chart.add("modularity", step, q);
        }

        t.note("The split with the highest modularity is the answer");
        show(g, t, shown, bestGroup);
        t.set("modularity", best);
        for (int[] edge : ends) {
            g.markEdge(edge[0], edge[1], bestGroup[edge[0]] == bestGroup[edge[1]] ? "done" : "rejected");
        }
        return new Result(bestGroup, best);
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Most crossed");
        t.legend("rejected", "Removed");
        t.legend("done", "Inside a community");
        TracedGraph g = t.graph("g", input.get("graph"));
        TracedPlot chart = t.plot("modularity", List.of("modularity"), "edges removed", "modularity");
        girvanNewman(g, chart, t);
    }
}
