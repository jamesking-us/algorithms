// Bidirectional search: breadth-first search from both ends at once, until the two meet.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class BidirectionalSearch {
    private BidirectionalSearch() {}

    /** One of the two searches: its queue, what it has reached, and how it got there. */
    private static final class Side {
        final TracedQueue queue;
        final int[] parent;
        final int[] dist; // -1: not reached by this search
        final String finished; // the state its processed nodes are shown in
        int processed; // how many nodes it has taken out of its queue

        Side(TracedGraph g, Tracer t, String name, int start, String finished) {
            this.queue = t.queue(name, "g");
            this.parent = new int[g.size()];
            Arrays.fill(parent, -1);
            this.dist = new int[g.size()];
            Arrays.fill(dist, -1);
            this.finished = finished;
            dist[start] = 0;
            g.setValue(start, 0);
            g.markNode(start, "frontier");
            queue.push(start);
        }
    }

    /**
     * Process every node now in the queue: one whole layer.
     * Returns the edge {u, v} on which this search first touches a node of the other one, or null.
     */
    private static int[] expandLayer(TracedGraph g, Side side, Side other) {
        for (int count = side.queue.size(); count > 0; count--) {
            int u = side.queue.pop();
            side.processed++;
            g.markNode(u, "active");
            for (int v : g.neighbors(u)) {
                if (other.dist[v] != -1) {
                    return new int[] {u, v}; // v belongs to the other search: the two have met
                }
                if (side.dist[v] == -1) {
                    side.dist[v] = side.dist[u] + 1;
                    side.parent[v] = u;
                    g.setValue(v, side.dist[v]);
                    g.markEdge(u, v, "tree");
                    g.markNode(v, "frontier");
                    side.queue.push(v);
                }
            }
            g.markNode(u, side.finished);
        }
        return null;
    }

    /** The nodes from `node` back to where this search started. */
    private static List<Integer> walkBack(Side side, int node) {
        List<Integer> nodes = new ArrayList<>();
        nodes.add(node);
        while (side.parent[nodes.get(nodes.size() - 1)] != -1) {
            nodes.add(side.parent[nodes.get(nodes.size() - 1)]);
        }
        return nodes;
    }

    /** Return the nodes of a shortest path from source to target, or an empty list if there is none. */
    public static List<Integer> findPath(TracedGraph g, Tracer t, int source, int target) {
        if (source == target) {
            g.markNode(source, "path");
            return List.of(source);
        }
        Side forward = new Side(g, t, "forward", source, "visited");
        Side backward = new Side(g, t, "backward", target, "done");

        int[] meeting = null;
        Side turn = forward;
        Side waiting = backward;
        while (meeting == null && !turn.queue.isEmpty() && !waiting.queue.isEmpty()) {
            meeting = expandLayer(g, turn, waiting);
            t.set("nodes processed", forward.processed + backward.processed);
            Side next = waiting;
            waiting = turn;
            turn = next;
        }
        if (meeting == null) {
            t.note("One search has nothing left to explore, so no path joins the two ends");
            return List.of();
        }

        // The meeting edge has one end in each search: a was reached from the source, b from the target.
        boolean forwardFound = forward.dist[meeting[0]] != -1;
        int a = forwardFound ? meeting[0] : meeting[1];
        int b = forwardFound ? meeting[1] : meeting[0];
        List<Integer> path = walkBack(forward, a);
        Collections.reverse(path);
        path.addAll(walkBack(backward, b));
        t.note("The searches meet on edge " + g.label(a) + " – " + g.label(b) + ": " + forward.dist[a] + " + 1 + "
                + backward.dist[b] + " = " + (path.size() - 1) + " edges");
        for (int k = 0; k < path.size(); k++) {
            g.markNode(path.get(k), "path");
            if (k + 1 < path.size()) {
                g.markEdge(path.get(k), path.get(k + 1), "path");
            }
        }
        return path;
    }

    /**
     * How many nodes ordinary breadth-first search from the source takes out of its queue
     * before it reaches the target, or before it gives up. Runs untraced, for comparison.
     */
    public static int nodesProcessedByPlainSearch(TracedGraph g, int source, int target) {
        List<List<Integer>> adjacent = new ArrayList<>();
        for (int u = 0; u < g.size(); u++) {
            adjacent.add(new ArrayList<>());
        }
        for (TracedGraph.Edge edge : g.edges()) {
            adjacent.get(edge.u()).add(edge.v());
            adjacent.get(edge.v()).add(edge.u());
        }
        boolean[] seen = new boolean[g.size()];
        seen[source] = true;
        List<Integer> queue = new ArrayList<>();
        queue.add(source);
        int processed = 0;
        while (processed < queue.size() && !seen[target]) {
            int u = queue.get(processed);
            processed++;
            for (int v : adjacent.get(u)) {
                if (!seen[v]) {
                    seen[v] = true;
                    queue.add(v);
                }
            }
        }
        return processed;
    }

    public static void run(Json input, Tracer t) {
        TracedGraph g = t.graph("g", input.get("graph"));
        int source = input.get("source").asInt();
        int target = input.get("target").asInt();
        findPath(g, t, source, target);
        int plain = nodesProcessedByPlainSearch(g, source, target);
        t.note("Breadth-first search from " + g.label(source) + " alone would have processed " + plain
                + " nodes to learn the same");
    }
}
