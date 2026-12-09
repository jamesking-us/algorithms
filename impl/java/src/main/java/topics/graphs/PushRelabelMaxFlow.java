// Push-relabel maximum flow: flood the network from a raised source, then let each node pass its surplus downhill.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A directed graph whose edge weights are capacities, with a height and an excess at each node. The
 * flow on an edge may leave a node holding more than it passes on: that surplus is its excess.
 */
public final class PushRelabelMaxFlow {
    private static final int HEIGHT = 0; // the two rows of the table
    private static final int EXCESS = 1;

    private final TracedGraph g;
    private final Tracer t;
    private final int[] tail;
    private final int[] head;
    private final int[] capacity;
    private final int[] flow;
    private final List<List<Integer>> touching = new ArrayList<>(); // the edges into and out of each node
    private final int[] height;
    private final int[] excess;
    private final int[] current; // where each node resumes in its list of edges
    private final TracedGrid table;
    private final TracedQueue active;
    private final boolean[] queued;
    private boolean explained; // whether the note about returning flow to the source has been shown

    public PushRelabelMaxFlow(TracedGraph g, Tracer t) {
        this.g = g;
        this.t = t;
        List<TracedGraph.Edge> edges = g.edges();
        this.tail = new int[edges.size()];
        this.head = new int[edges.size()];
        this.capacity = new int[edges.size()];
        this.flow = new int[edges.size()];
        for (int k = 0; k < edges.size(); k++) {
            tail[k] = edges.get(k).u();
            head[k] = edges.get(k).v();
            capacity[k] = (int) edges.get(k).weight();
        }
        int n = g.size();
        List<String> names = new ArrayList<>();
        for (int u = 0; u < n; u++) {
            touching.add(new ArrayList<>());
            names.add(g.label(u));
        }
        this.height = new int[n];
        this.excess = new int[n];
        this.current = new int[n];
        this.table = t.table("nodes", List.of("height", "excess"), names);
        this.active = t.queue("active", "g");
        this.queued = new boolean[n];
        for (int k = 0; k < capacity.length; k++) {
            g.labelEdge(tail[k], head[k], "0/" + capacity[k]);
            touching.get(tail[k]).add(k);
            touching.get(head[k]).add(k);
        }
        for (int u = 0; u < n; u++) {
            table.set(HEIGHT, u, 0);
            table.set(EXCESS, u, 0);
        }
    }

    private int otherEnd(int k, int u) {
        return tail[k] == u ? head[k] : tail[k];
    }

    /** How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards. */
    private int room(int k, int u) {
        return tail[k] == u ? capacity[k] - flow[k] : flow[k];
    }

    /** Move `amount` of u's excess along edge k. Against the edge's direction, that removes flow. */
    private void push(int k, int u, int amount) {
        int v = otherEnd(k, u);
        flow[k] += tail[k] == u ? amount : -amount;
        g.labelEdge(tail[k], head[k], flow[k] + "/" + capacity[k]);
        if (flow[k] == capacity[k]) {
            g.markEdge(tail[k], head[k], "rejected"); // full: no room left forwards
        } else if (flow[k] > 0) {
            g.markEdge(tail[k], head[k], "visited");
        } else {
            g.markEdge(tail[k], head[k], "idle");
        }
        excess[u] -= amount;
        table.set(EXCESS, u, excess[u]);
        excess[v] += amount;
        table.set(EXCESS, v, excess[v]);
    }

    private void setHeight(int u, int h) {
        height[u] = h;
        table.set(HEIGHT, u, h);
        g.setValue(u, h);
    }

    /** Raise u to one above its lowest neighbour that it can still send to. */
    private void relabel(int u) {
        int lowest = -1;
        for (int k : touching.get(u)) {
            int v = otherEnd(k, u);
            if (room(k, u) > 0 && (lowest == -1 || height[v] < lowest)) {
                lowest = height[v];
            }
        }
        setHeight(u, lowest + 1);
    }

    private void activate(int v) {
        if (!queued[v]) {
            queued[v] = true;
            active.push(v);
            g.markNode(v, "frontier");
        }
    }

    /** Push u's excess downhill, one step at a time, raising u whenever nothing below it has room. */
    private void discharge(int u, int source, int sink) {
        g.markNode(u, "active");
        while (excess[u] > 0) {
            if (current[u] == touching.get(u).size()) {
                relabel(u);
                current[u] = 0;
                continue;
            }
            int k = touching.get(u).get(current[u]);
            int v = otherEnd(k, u);
            if (room(k, u) > 0) {
                g.inspect(tail[k], head[k]);
                if (height[u] == height[v] + 1) {
                    if (v == source && !explained) {
                        explained = true;
                        t.note(g.label(u) + " is higher than the source: its surplus goes back where it came from");
                    }
                    push(k, u, Math.min(excess[u], room(k, u)));
                    if (v != source && v != sink) {
                        activate(v);
                    }
                    continue;
                }
            }
            current[u]++;
        }
        g.markNode(u, "idle");
    }

    /** The flow on each edge, in the order the graph lists its edges. */
    public int[] flow() {
        return flow;
    }

    /** Flood from the source until no node has excess, then mark a minimum cut. Returns the value of the maximum flow. */
    public int maxFlow(int source, int sink) {
        int n = g.size();
        g.markNode(sink, "target");
        for (int u = 0; u < n; u++) {
            g.setValue(u, 0);
        }
        setHeight(source, n);
        for (int k : touching.get(source)) {
            if (tail[k] == source) {
                push(k, source, capacity[k]); // fill every edge out of the source
                if (head[k] != sink) {
                    activate(head[k]);
                }
            }
        }

        while (!active.isEmpty()) {
            int u = active.pop();
            queued[u] = false;
            discharge(u, source, sink);
        }

        int total = excess[sink];
        t.set("total flow", total);
        // Some height between 0 and n is empty, and flow never goes down more than one step:
        // nothing can cross that gap, so the nodes above it are the source's side of a minimum cut.
        int gap = 1;
        while (atHeight(gap)) {
            gap++;
        }
        t.note("No node has excess and none is at height " + gap
                + ". The nodes above that gap are the source's side of a minimum cut");
        boolean[] sourceSide = new boolean[n];
        for (int u = 0; u < n; u++) {
            sourceSide[u] = height[u] > gap;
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

    private boolean atHeight(int h) {
        for (int x : height) {
            if (x == h) {
                return true;
            }
        }
        return false;
    }

    public static void run(Json input, Tracer t) {
        new PushRelabelMaxFlow(t.graph("g", input.get("graph")), t)
                .maxFlow(input.get("source").asInt(), input.get("sink").asInt());
    }
}
