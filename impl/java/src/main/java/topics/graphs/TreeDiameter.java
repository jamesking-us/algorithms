// Tree diameter: the longest path in a tree, found with two searches. The node farthest from anywhere is one end of it.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class TreeDiameter {
    private TreeDiameter() {}

    /** The farthest node, and every node's distance and parent on its path from the start. */
    record Search(int far, int[] distance, int[] parent) {}

    /** The length of the longest path and the path itself. */
    public record Diameter(int length, List<Integer> path) {}

    /**
     * Breadth-first search of the tree from start, adding up edge weights along the way.
     *
     * <p>Returns the farthest node (the first in node order if several tie), every node's distance and every node's
     * parent on its path from start. In a tree each node has exactly one such path, so the first distance found for
     * a node is its only one.
     */
    static Search farthest(TracedGraph g, TracedQueue queue, int start) {
        int n = g.size();
        int[] distance = new int[n];
        Arrays.fill(distance, -1);
        int[] parent = new int[n];
        Arrays.fill(parent, -1);
        distance[start] = 0;
        g.setValue(start, 0);
        g.markNode(start, "pivot");
        queue.push(start);
        while (!queue.isEmpty()) {
            int u = queue.pop();
            if (u != start) {
                g.markNode(u, "visited");
            }
            for (int v : g.neighbors(u)) {
                if (distance[v] == -1) {
                    distance[v] = distance[u] + (int) g.weight(u, v);
                    parent[v] = u;
                    g.setValue(v, distance[v]);
                    g.markEdge(u, v, "tree");
                    g.markNode(v, "frontier");
                    queue.push(v);
                }
            }
        }
        int far = start;
        for (int v = 0; v < n; v++) {
            if (distance[v] > distance[far]) {
                far = v;
            }
        }
        g.markNode(far, "target");
        return new Search(far, distance, parent);
    }

    /** Return the length of the longest path in the tree and the path itself, as a list of nodes. */
    public static Diameter treeDiameter(TracedGraph g, Tracer t, int start) {
        TracedQueue queue = t.queue("queue", "g");
        Search first = farthest(g, queue, start);
        int end = first.far();
        t.note(g.label(end) + " is farthest from " + g.label(start)
                + ", so it is one end of a longest path. Search again from " + g.label(end));
        for (int v = 0; v < g.size(); v++) {
            g.clearValue(v);
            if (v != end) {
                g.markNode(v, "idle");
            }
            if (first.parent()[v] != -1) {
                g.markEdge(first.parent()[v], v, "idle");
            }
        }

        Search second = farthest(g, queue, end);
        int other = second.far();
        List<Integer> path = new ArrayList<>(List.of(other));
        g.markNode(other, "path");
        while (path.get(path.size() - 1) != end) {
            int v = path.get(path.size() - 1);
            g.markEdge(second.parent()[v], v, "path");
            g.markNode(second.parent()[v], "path");
            path.add(second.parent()[v]);
        }
        t.set("diameter", second.distance()[other]);
        return new Diameter(second.distance()[other], path);
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Start");
        t.legend("target", "Farthest");
        treeDiameter(t.graph("g", input.get("graph")), t, input.get("start").asInt());
    }
}
