// Dinic's maximum flow: layer the network by distance from the source, then fill every shortest path at once.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** A directed graph whose edge weights are capacities, and the flow currently on each edge. */
public final class DinicMaxFlow {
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
    private final int[] level; // how many edges from the source, or -1 if out of reach
    private final int[] nextEdge; // where each node resumes in its list of edges
    private final boolean[] deadEnd;
    private boolean explained; // whether the note about dead ends has been shown
    private int phases;

    public DinicMaxFlow(TracedGraph g, Tracer t) {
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
            touching.get(tail[k]).add(k);
            touching.get(head[k]).add(k);
        }
        this.level = new int[g.size()];
        Arrays.fill(level, -1);
        this.nextEdge = new int[g.size()];
        this.deadEnd = new boolean[g.size()];
    }

    private int otherEnd(int k, int u) {
        return tail[k] == u ? head[k] : tail[k];
    }

    /** How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards. */
    private int room(int k, int u) {
        return tail[k] == u ? capacity[k] - flow[k] : flow[k];
    }

    /** Colour edge k by how full it is. */
    private void show(int k) {
        if (flow[k] == capacity[k]) {
            g.markEdge(tail[k], head[k], "rejected"); // full: no room left forwards
        } else if (flow[k] > 0) {
            g.markEdge(tail[k], head[k], "visited");
        } else {
            g.markEdge(tail[k], head[k], "idle");
        }
    }

    /**
     * Breadth-first search using only edges with room: give every node it reaches its level.
     * Returns whether the sink was reached, and stops there: nothing as far away as the sink
     * can be on a shortest path to it. Each node's pointer goes back to its first edge.
     */
    private boolean findLevels(int source, int sink) {
        int n = g.size();
        for (int u = 0; u < n; u++) {
            if (deadEnd[u]) {
                deadEnd[u] = false;
                g.markNode(u, "idle");
            }
        }
        boolean[] shown = new boolean[n];
        for (int u = 0; u < n; u++) {
            shown[u] = level[u] != -1;
        }
        Arrays.fill(level, -1);
        Arrays.fill(nextEdge, 0);
        level[source] = 0;
        g.setValue(source, 0);
        List<Integer> queue = new ArrayList<>(List.of(source));
        for (int next = 0; next < queue.size() && level[sink] == -1; next++) {
            int u = queue.get(next);
            for (int k : touching.get(u)) {
                int v = otherEnd(k, u);
                if (room(k, u) > 0 && level[v] == -1 && level[sink] == -1) {
                    g.inspect(tail[k], head[k]);
                    level[v] = level[u] + 1;
                    g.setValue(v, level[v]);
                    queue.add(v);
                }
            }
        }
        for (int u = 0; u < n; u++) {
            if (shown[u] && level[u] == -1) {
                g.clearValue(u); // reached in the last phase, out of reach now
            }
        }
        return level[sink] != -1;
    }

    /**
     * Depth-first search: send up to limit from u to the sink along one path that gains a level at
     * every step. Returns how much was sent. An edge that turns out to be useless is never looked
     * at again in this phase, because the node's pointer has moved past it.
     */
    private int send(int u, int sink, int limit) {
        if (u == sink) {
            t.set("bottleneck", limit);
            return limit;
        }
        t.enter("send", "node", g.label(u), "limit", limit);
        while (nextEdge[u] < touching.get(u).size()) {
            int k = touching.get(u).get(nextEdge[u]);
            int v = otherEnd(k, u);
            if (room(k, u) > 0 && level[v] == level[u] + 1 && !deadEnd[v]) {
                g.markEdge(tail[k], head[k], "path");
                int sent = send(v, sink, Math.min(limit, room(k, u)));
                if (sent > 0) {
                    push(k, u, sent);
                    t.exit();
                    return sent; // the pointer stays: this edge may have room for the next path too
                }
                show(k);
                if (!explained) {
                    explained = true;
                    t.note("Nothing more can leave " + g.label(v) + " in this phase. " + g.label(u)
                            + "'s pointer moves on, so the phase never tries " + g.label(tail[k]) + " → "
                            + g.label(head[k]) + " again");
                }
            }
            nextEdge[u]++;
        }
        if (level[u] > 0) {
            deadEnd[u] = true; // nothing more can leave u in this phase
            g.markNode(u, "rejected");
        }
        t.exit();
        return 0;
    }

    /** Send `amount` more out of u along edge k. Against the edge's direction, that removes flow. */
    private void push(int k, int u, int amount) {
        if (tail[k] != u) {
            t.note("The path runs backwards along " + g.label(tail[k]) + " → " + g.label(head[k]) + ": " + amount
                    + " of that edge's flow is sent another way");
        }
        flow[k] += tail[k] == u ? amount : -amount;
        table.set(FLOW, k, flow[k]);
        show(k);
    }

    /** The flow on each edge, in the order the graph lists its edges. */
    public int[] flow() {
        return flow;
    }

    /** How many phases the last call of maxFlow took. */
    public int phases() {
        return phases;
    }

    /** Push flow phase by phase until the sink is out of reach, then mark a minimum cut. Returns the value of the maximum flow. */
    public int maxFlow(int source, int sink) {
        g.markNode(sink, "target");
        int total = 0;
        t.set("total flow", 0);
        int everything = 0; // no flow can exceed what leaves the source
        for (int k = 0; k < capacity.length; k++) {
            if (tail[k] == source) {
                everything += capacity[k];
            }
        }

        phases = 0;
        while (findLevels(source, sink)) {
            phases++;
            t.set("phase", phases);
            // A blocking flow: keep sending along level-gaining paths until none is left.
            int sent = send(source, sink, everything);
            while (sent > 0) {
                total += sent;
                t.set("total flow", total);
                sent = send(source, sink, everything);
            }
        }

        t.note("The sink has no level: no path with room is left. The nodes with a level are the source's side of a minimum cut");
        boolean[] sourceSide = new boolean[g.size()];
        for (int u = 0; u < g.size(); u++) {
            sourceSide[u] = level[u] != -1;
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
        new DinicMaxFlow(t.graph("g", input.get("graph")), t)
                .maxFlow(input.get("source").asInt(), input.get("sink").asInt());
    }
}
