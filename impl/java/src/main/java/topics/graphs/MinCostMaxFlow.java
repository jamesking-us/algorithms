// Minimum-cost maximum flow: keep sending flow along the cheapest path that still has room.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

/** A directed graph whose edge weights are costs per unit of flow, with a capacity and a flow on each edge. */
public final class MinCostMaxFlow {
    private final TracedGraph g;
    private final Tracer t;
    private final int[] tail;
    private final int[] head;
    private final int[] cost;
    private final int[] capacity;
    private final int[] flow;
    private int[] dist; // each node's cost from the source, where it has been reached
    private int[] via; // the edge each node was reached by, or -1
    private int[] cameFrom; // the node at the far end of that edge, or -1
    private final boolean[] reached;
    private int spent;

    public MinCostMaxFlow(TracedGraph g, Tracer t, int[] capacity) {
        this.g = g;
        this.t = t;
        List<TracedGraph.Edge> edges = g.edges();
        this.tail = new int[edges.size()];
        this.head = new int[edges.size()];
        this.cost = new int[edges.size()];
        this.capacity = capacity.clone();
        this.flow = new int[edges.size()];
        this.reached = new boolean[g.size()];
        for (int k = 0; k < edges.size(); k++) {
            tail[k] = edges.get(k).u();
            head[k] = edges.get(k).v();
            cost[k] = (int) edges.get(k).weight();
        }
        for (int k = 0; k < this.capacity.length; k++) {
            g.labelEdge(tail[k], head[k], "0/" + this.capacity[k] + " $" + cost[k]);
        }
    }

    /** Write flow/capacity and the cost on edge k, and colour it by how full it is. */
    private void show(int k) {
        g.labelEdge(tail[k], head[k], flow[k] + "/" + capacity[k] + " $" + cost[k]);
        if (flow[k] == capacity[k]) {
            g.markEdge(tail[k], head[k], "rejected"); // full: no room left forwards
        } else if (flow[k] > 0) {
            g.markEdge(tail[k], head[k], "visited");
        } else {
            g.markEdge(tail[k], head[k], "idle");
        }
    }

    /**
     * Bellman-Ford from the source over every direction that has room. Going forwards along an edge
     * costs its cost; going backwards cancels flow and earns the cost back.
     */
    private void cheapestPaths(int source) {
        int n = g.size();
        for (int u = 0; u < n; u++) {
            if (reached[u]) {
                reached[u] = false;
                g.clearValue(u);
            }
        }
        dist = new int[n];
        via = new int[n];
        cameFrom = new int[n];
        Arrays.fill(via, -1);
        Arrays.fill(cameFrom, -1);
        reached[source] = true;
        g.setValue(source, 0);
        for (int round = 0; round < n - 1; round++) {
            boolean changed = false;
            for (int k = 0; k < capacity.length; k++) {
                for (boolean forwards : new boolean[] {true, false}) {
                    int u = forwards ? tail[k] : head[k];
                    int v = forwards ? head[k] : tail[k];
                    int price = forwards ? cost[k] : -cost[k];
                    int room = forwards ? capacity[k] - flow[k] : flow[k];
                    if (room > 0 && reached[u] && (!reached[v] || dist[u] + price < dist[v])) {
                        g.inspect(tail[k], head[k]);
                        reached[v] = true;
                        dist[v] = dist[u] + price;
                        via[v] = k;
                        cameFrom[v] = u;
                        g.setValue(v, dist[v]);
                        changed = true;
                    }
                }
            }
            if (!changed) {
                break;
            }
        }
    }

    /** The flow on each edge, in the order the graph lists its edges. */
    public int[] flow() {
        return flow;
    }

    /** The total cost of the flow found by the last call to solve. */
    public int spent() {
        return spent;
    }

    /** Send flow along cheapest paths until none has room. Returns the value of the maximum flow. */
    public int solve(int source, int sink) {
        g.markNode(sink, "target");
        int total = 0;
        spent = 0;
        t.set("total flow", 0);
        t.set("total cost", 0);

        cheapestPaths(source);
        while (reached[sink]) {
            // Walk back from the sink: each step is {edge, the node the flow leaves}.
            List<int[]> steps = new ArrayList<>();
            int v = sink;
            while (v != source) {
                steps.add(new int[] {via[v], cameFrom[v]});
                v = cameFrom[v];
            }
            Collections.reverse(steps);

            int bottleneck = -1;
            for (int[] step : steps) {
                int k = step[0];
                int room = step[1] == tail[k] ? capacity[k] - flow[k] : flow[k];
                if (bottleneck == -1 || room < bottleneck) {
                    bottleneck = room;
                }
            }
            for (int[] step : steps) {
                g.markEdge(tail[step[0]], head[step[0]], "path");
            }
            t.set("path cost", dist[sink]);
            t.set("bottleneck", bottleneck);
            for (int[] step : steps) {
                int k = step[0];
                if (tail[k] != step[1]) {
                    t.note("The path runs backwards along " + g.label(tail[k]) + " → " + g.label(head[k]) + ": "
                            + bottleneck + " of that edge's flow is taken off it, and its cost of " + cost[k]
                            + " a unit is refunded");
                    flow[k] -= bottleneck;
                } else {
                    flow[k] += bottleneck;
                }
                show(k);
            }
            total += bottleneck;
            spent += bottleneck * dist[sink];
            t.set("total flow", total);
            t.set("total cost", spent);
            cheapestPaths(source);
        }

        t.note("No path with room is left: the flow is as large as it can be, and no maximum flow costs less");
        return total;
    }

    public static void run(Json input, Tracer t) {
        new MinCostMaxFlow(t.graph("g", input.get("graph")), t, input.get("capacity").asIntArray())
                .solve(input.get("source").asInt(), input.get("sink").asInt());
    }
}
