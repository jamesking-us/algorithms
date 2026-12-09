// Eulerian path: Hierholzer's algorithm walks until it is stuck, then backs up to pick up the edges it missed.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedList;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class EulerianPath {
    private EulerianPath() {}

    /** Return the nodes of a walk that uses every edge exactly once, or nothing if there is no such walk. */
    public static int[] eulerianTrail(TracedGraph g, Tracer t) {
        int n = g.size();
        List<TracedGraph.Edge> ends = g.edges();
        List<List<Integer>> touching = new ArrayList<>(); // the edges at each node
        for (int u = 0; u < n; u++) {
            touching.add(new ArrayList<>());
        }
        for (int k = 0; k < ends.size(); k++) {
            touching.get(ends.get(k).u()).add(k);
            touching.get(ends.get(k).v()).add(k);
        }

        // A walk enters and leaves a node in pairs of edges, so only its two ends may have an odd number.
        int[] unused = new int[n]; // edges at each node that the walk has not used yet
        List<Integer> odd = new ArrayList<>();
        for (int u = 0; u < n; u++) {
            unused[u] = touching.get(u).size();
            g.setValue(u, unused[u]);
            if (unused[u] % 2 == 1) {
                odd.add(u);
            }
        }
        for (int u : odd) {
            g.markNode(u, "target");
        }
        t.set("odd nodes", odd.size());
        if (odd.size() > 2) {
            t.note(odd.size() + " nodes have an odd number of edges. A walk uses up the edges of every node "
                    + "it passes through two at a time, so only its two ends can be odd: no walk uses every edge once");
            return new int[0];
        }
        int start = 0;
        if (odd.size() == 2) {
            t.note("Two nodes are odd, so the walk must start at one and end at the other. Start at "
                    + g.label(odd.get(0)));
            start = odd.get(0);
        } else {
            t.note("No node is odd, so the walk can start anywhere and will end where it started");
            while (start < n - 1 && unused[start] == 0) {
                start++;
            }
        }

        boolean[] used = new boolean[ends.size()];
        int[] looked = new int[n]; // how many of each node's edges the walk has already looked at
        TracedStack stack = t.stack("stack", "g");
        TracedList trail = t.list("trail", "g");
        stack.push(start);
        g.markNode(start, "active");
        while (!stack.isEmpty()) {
            int u = stack.top();
            List<Integer> here = touching.get(u);
            while (looked[u] < here.size() && used[here.get(looked[u])]) {
                looked[u]++;
            }
            if (looked[u] < here.size()) {
                // Walk on along an unused edge.
                int k = here.get(looked[u]);
                int v = ends.get(k).u() == u ? ends.get(k).v() : ends.get(k).u();
                used[k] = true;
                g.markEdge(u, v, "tree");
                unused[u]--;
                g.setValue(u, unused[u]);
                unused[v]--;
                g.setValue(v, unused[v]);
                g.markNode(u, "frontier");
                stack.push(v);
                g.markNode(v, "active");
            } else {
                // Stuck: every edge here is used, so this node's place in the trail is settled.
                stack.pop();
                g.markNode(u, "done");
                if (!trail.isEmpty()) {
                    g.markEdge(trail.get(trail.size() - 1), u, "path");
                }
                trail.append(u);
            }
        }

        if (trail.size() != ends.size() + 1) {
            t.note("The walk is over but some edges were never reached: the graph is in separate pieces, so no walk "
                    + "uses them all");
            return new int[0];
        }
        return trail.toArray();
    }

    public static void run(Json input, Tracer t) {
        eulerianTrail(t.graph("g", input.get("graph")), t);
    }
}
