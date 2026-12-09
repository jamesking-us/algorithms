// Edmonds-Karp maximum flow: keep pushing flow along the shortest path that still has room.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

/** A directed graph whose edge weights are capacities, and the flow currently on each edge. */
public final class EdmondsKarpMaxFlow {
    private static final int FLOW = 0; // the two rows of the table
    private static final int CAPACITY = 1;

    private final TracedGraph g;
    private final Tracer t;
    private final TracedGrid table;
    private final int[] tail;
    private final int[] head;
    private final int[] capacity;
    private final int[] flow;
    private final List<List<Integer>> touching = new ArrayList<>(); // the edges into and out of each node

    public EdmondsKarpMaxFlow(TracedGraph g, Tracer t) {
        this.g = g;
        this.t = t;
        List<TracedGraph.Edge> edges = g.edges();
        this.tail = new int[edges.size()];
        this.head = new int[edges.size()];
        this.capacity = new int[edges.size()];
        this.flow = new int[edges.size()];
        List<String> names = new ArrayList<>();
        for (int k = 0; k < edges.size(); k++) {
            tail[k] = edges.get(k).u();
            head[k] = edges.get(k).v();
            capacity[k] = (int) edges.get(k).weight();
            names.add(g.label(tail[k]) + "→" + g.label(head[k]));
        }
        this.table = t.table("edges", List.of("flow", "limit"), names);
        for (int u = 0; u < g.size(); u++) {
            touching.add(new ArrayList<>());
        }
        for (int k = 0; k < capacity.length; k++) {
            table.set(CAPACITY, k, capacity[k]);
            table.set(FLOW, k, 0);
            g.labelEdge(tail[k], head[k], "0/" + capacity[k]);
            touching.get(tail[k]).add(k);
            touching.get(head[k]).add(k);
        }
    }

    private int otherEnd(int k, int u) {
        return tail[k] == u ? head[k] : tail[k];
    }

    /** How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards. */
    private int room(int k, int u) {
        return tail[k] == u ? capacity[k] - flow[k] : flow[k];
    }

    /**
     * Breadth-first search using only edges with room. Returns, for every node reached, the edge it
     * was reached by (-1 for the source and for nodes not reached). The search stops as soon as it
     * reaches the sink.
     */
    private int[] search(int source, int sink) {
        int[] via = new int[g.size()];
        Arrays.fill(via, -1);
        List<Integer> queue = new ArrayList<>(List.of(source));
        for (int next = 0; next < queue.size(); next++) {
            int u = queue.get(next);
            for (int k : touching.get(u)) {
                int v = otherEnd(k, u);
                if (room(k, u) > 0 && v != source && via[v] == -1) {
                    g.inspect(tail[k], head[k]);
                    via[v] = k;
                    queue.add(v);
                    if (v == sink) {
                        return via;
                    }
                }
            }
        }
        return via;
    }

    /** Send `amount` more out of u along edge k. Against the edge's direction, that removes flow. */
    private void push(int k, int u, int amount) {
        flow[k] += tail[k] == u ? amount : -amount;
        table.set(FLOW, k, flow[k]);
        g.labelEdge(tail[k], head[k], flow[k] + "/" + capacity[k]);
        if (flow[k] == capacity[k]) {
            g.markEdge(tail[k], head[k], "rejected"); // full: no room left forwards
        } else if (flow[k] > 0) {
            g.markEdge(tail[k], head[k], "visited");
        } else {
            g.markEdge(tail[k], head[k], "idle");
        }
    }

    /** The flow on each edge, in the order the graph lists its edges. */
    public int[] flow() {
        return flow;
    }

    /** Push flow until no path has room, then mark a minimum cut. Returns the value of the maximum flow. */
    public int maxFlow(int source, int sink) {
        g.markNode(sink, "target");
        int total = 0;
        t.set("total flow", 0);

        int[] via = search(source, sink);
        while (via[sink] != -1) {
            // Walk back from the sink to recover the path: each step is {edge, the node the flow leaves}.
            List<int[]> steps = new ArrayList<>();
            int v = sink;
            while (v != source) {
                int u = otherEnd(via[v], v);
                steps.add(new int[] {via[v], u});
                v = u;
            }
            Collections.reverse(steps);

            int bottleneck = room(steps.get(0)[0], steps.get(0)[1]);
            for (int[] step : steps) {
                bottleneck = Math.min(bottleneck, room(step[0], step[1]));
            }
            for (int[] step : steps) {
                g.markEdge(tail[step[0]], head[step[0]], "path");
            }
            t.set("bottleneck", bottleneck);
            for (int[] step : steps) {
                int k = step[0];
                if (tail[k] != step[1]) {
                    t.note("The path runs backwards along " + g.label(tail[k]) + " → " + g.label(head[k]) + ": "
                            + bottleneck + " of that edge's flow is sent another way");
                }
                push(k, step[1], bottleneck);
            }
            total += bottleneck;
            t.set("total flow", total);
            via = search(source, sink);
        }

        t.note("The search no longer reaches the sink. What it did reach is the source's side of a minimum cut");
        boolean[] sourceSide = new boolean[g.size()];
        for (int u = 0; u < g.size(); u++) {
            sourceSide[u] = u == source || via[u] != -1;
            if (sourceSide[u]) {
                g.markNode(u, "visited");
            }
        }
        int cut = 0;
        for (int k = 0; k < capacity.length; k++) {
            if (sourceSide[tail[k]] && !sourceSide[head[k]]) {
                g.markEdge(tail[k], head[k], "target");
                cut += capacity[k];
            }
        }
        t.set("cut capacity", cut);
        return total;
    }

    public static void run(Json input, Tracer t) {
        new EdmondsKarpMaxFlow(t.graph("g", input.get("graph")), t)
                .maxFlow(input.get("source").asInt(), input.get("sink").asInt());
    }
}
