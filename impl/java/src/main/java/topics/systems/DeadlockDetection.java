// Deadlock detection: when every resource has a single instance, the processes are deadlocked
// exactly when the wait-for graph has a cycle. Build that graph from the resource-allocation graph,
// then search it depth first for a cycle.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class DeadlockDetection {
    private DeadlockDetection() {}

    private enum State { UNSEEN, ON_PATH, FINISHED }

    /** A wait-for edge: process p waits for process q, because q holds resource via. */
    private record WaitFor(int p, int q, int via) {}

    /**
     * In the resource-allocation graph an edge P -> R is a request and R -> Q an assignment.
     * P waits for Q when it requests a resource that Q holds. Return the wait-for edges, each with
     * the resource it goes through.
     */
    private static List<WaitFor> waitForEdges(TracedGraph rag, int processes) {
        List<WaitFor> edges = new ArrayList<>();
        for (int p = 0; p < processes; p++) {
            for (int r : rag.neighbors(p)) { // p requests r
                for (int q : rag.neighbors(r)) { // r is held by q
                    if (find(edges, p, q) < 0) {
                        edges.add(new WaitFor(p, q, r));
                    }
                }
            }
        }
        return edges;
    }

    /** The position of the edge p -> q, or -1. */
    private static int find(List<WaitFor> edges, int p, int q) {
        for (int k = 0; k < edges.size(); k++) {
            if (edges.get(k).p() == p && edges.get(k).q() == q) {
                return k;
            }
        }
        return -1;
    }

    /**
     * Return the processes on one cycle of the wait-for graph, in the order they wait for one
     * another, or an empty array if there is no cycle.
     */
    private static int[] findDeadlock(TracedGraph g, Tracer t) {
        State[] state = new State[g.size()];
        Arrays.fill(state, State.UNSEEN);
        int[] parent = new int[g.size()];
        Arrays.fill(parent, -1);
        TracedList cycle = t.list("deadlocked", "wait-for");
        for (int start = 0; start < g.size(); start++) {
            if (state[start] == State.UNSEEN && visit(g, t, start, state, parent, cycle)) {
                break;
            }
        }
        return cycle.toArray();
    }

    /** Follow everything u waits for. Return true as soon as a cycle has been found. */
    private static boolean visit(TracedGraph g, Tracer t, int u, State[] state, int[] parent, TracedList cycle) {
        t.enter("visit", "process", g.label(u));
        state[u] = State.ON_PATH;
        g.markNode(u, "active");
        boolean found = false;
        for (int v : g.neighbors(u)) {
            if (state[v] == State.ON_PATH) {
                recordCycle(g, u, v, parent, cycle); // v waits, through the path, for u, and u waits for v
                found = true;
            } else if (state[v] == State.UNSEEN) {
                parent[v] = u;
                g.markEdge(u, v, "tree");
                found = visit(g, t, v, state, parent, cycle);
            } else {
                g.markEdge(u, v, "rejected"); // v is finished: nothing it waits for leads back here
            }
            if (found) {
                break;
            }
        }
        if (!found) {
            state[u] = State.FINISHED;
            g.markNode(u, "visited");
        }
        t.exit();
        return found;
    }

    /** The cycle is the path from v down to u, followed by the edge u -> v. */
    private static void recordCycle(TracedGraph g, int u, int v, int[] parent, TracedList cycle) {
        List<Integer> nodes = new ArrayList<>(List.of(u));
        while (nodes.get(nodes.size() - 1) != v) {
            nodes.add(parent[nodes.get(nodes.size() - 1)]);
        }
        Collections.reverse(nodes);
        for (int k = 0; k < nodes.size(); k++) {
            cycle.append(nodes.get(k));
            g.markNode(nodes.get(k), "path");
            g.markEdge(nodes.get(k), nodes.get((k + 1) % nodes.size()), "path");
        }
    }

    /**
     * The wait-for graph in the standard input shape, which is what the tracer builds graphs from.
     * It is written out as JSON text and parsed; labels must not contain quotes or backslashes.
     */
    private static Json graphSpec(List<Json> nodes, List<WaitFor> edges) {
        StringBuilder text = new StringBuilder("{\"directed\": true, \"nodes\": [");
        for (int k = 0; k < nodes.size(); k++) {
            Json node = nodes.get(k);
            text.append(k == 0 ? "" : ", ").append("{\"label\": \"").append(node.get("label").asString()).append('"');
            if (node.has("x") && node.has("y")) {
                text.append(", \"x\": ").append(node.get("x").asDouble());
                text.append(", \"y\": ").append(node.get("y").asDouble());
            }
            text.append('}');
        }
        text.append("], \"edges\": [");
        for (int k = 0; k < edges.size(); k++) {
            text.append(k == 0 ? "" : ", ").append('[').append(edges.get(k).p()).append(", ").append(edges.get(k).q()).append(']');
        }
        return Json.parse(text.append("]}").toString());
    }

    /** Detect a deadlock among the first {@code processes} nodes of the resource-allocation graph. */
    public static int[] detect(Json graph, int processes, Tracer t) {
        TracedGraph rag = t.graph("resources", graph);
        List<WaitFor> edges = waitForEdges(rag, processes);
        TracedGraph waitFor = t.graph("wait-for", graphSpec(graph.get("nodes").asList().subList(0, processes), edges));
        int[] cycle = findDeadlock(waitFor, t);
        if (cycle.length == 0) {
            t.note("Every process finished without waiting, through others, for itself: no deadlock");
            return cycle;
        }
        List<String> names = new ArrayList<>();
        for (int p : cycle) {
            names.add(waitFor.label(p));
        }
        t.note(String.join(", ", names) + " wait for one another in a circle: they are deadlocked");
        for (int k = 0; k < cycle.length; k++) {
            int p = cycle[k];
            int q = cycle[(k + 1) % cycle.length];
            int r = edges.get(find(edges, p, q)).via();
            rag.markNode(p, "path");
            rag.markNode(r, "path");
            rag.markEdge(p, r, "path");
            rag.markEdge(r, q, "path");
        }
        return cycle;
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Deadlocked");
        detect(input.get("graph"), input.get("processes").asInt(), t);
    }
}
