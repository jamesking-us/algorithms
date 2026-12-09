// Cycle detection in a directed graph: depth-first search that watches its own path.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class CycleDetection {
    private CycleDetection() {}

    private enum State { UNSEEN, ON_PATH, FINISHED }

    /** Return the nodes of one cycle, in the order the edges run, or an empty array if there is none. */
    public static int[] findCycle(TracedGraph g, Tracer t) {
        State[] state = new State[g.size()];
        Arrays.fill(state, State.UNSEEN);
        int[] parent = new int[g.size()];
        Arrays.fill(parent, -1);
        TracedList cycle = t.list("cycle", "g");

        for (int start = 0; start < g.size(); start++) {
            if (state[start] == State.UNSEEN && visit(g, t, start, state, parent, cycle)) {
                break;
            }
        }
        if (cycle.isEmpty()) {
            t.note("Every node finished without an edge back to the current path: no cycle");
        }
        return cycle.toArray();
    }

    /** Explore everything reachable from u. Return true as soon as a cycle has been found. */
    private static boolean visit(TracedGraph g, Tracer t, int u, State[] state, int[] parent, TracedList cycle) {
        t.enter("visit", "node", g.label(u));
        state[u] = State.ON_PATH;
        g.markNode(u, "active");
        boolean found = false;
        for (int v : g.neighbors(u)) {
            if (state[v] == State.ON_PATH) {
                recordCycle(g, u, v, parent, cycle); // v leads to u, and u -> v closes the loop
                found = true;
            } else if (state[v] == State.UNSEEN) {
                parent[v] = u;
                g.markEdge(u, v, "tree");
                found = visit(g, t, v, state, parent, cycle);
            } else {
                g.markEdge(u, v, "rejected"); // v is finished: nothing beyond it leads back here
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
        List<Integer> nodes = new ArrayList<>();
        nodes.add(u);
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

    public static void run(Json input, Tracer t) {
        findCycle(t.graph("g", input.get("graph")), t);
    }
}
