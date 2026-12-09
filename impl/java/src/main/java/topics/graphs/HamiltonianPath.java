// Hamiltonian path by backtracking: extend a path to an unvisited neighbour, and step back from every dead end.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** The path built so far, kept on a stack, and which nodes it already visits. */
public final class HamiltonianPath {
    private final TracedGraph g;
    private final Tracer t;
    private final boolean cycle; // whether the path must also close up into a cycle
    private final TracedStack stack;
    private final List<Integer> path = new ArrayList<>();
    private final boolean[] onPath;

    public HamiltonianPath(TracedGraph g, Tracer t, boolean cycle) {
        this.g = g;
        this.t = t;
        this.cycle = cycle;
        this.stack = t.stack("path", "g");
        this.onPath = new boolean[g.size()];
    }

    /** Add u to the path and try to finish it from there. If that fails, take u off again and return false. */
    private boolean extend(int u) {
        if (!path.isEmpty()) {
            g.markEdge(path.get(path.size() - 1), u, "path");
        }
        path.add(u);
        onPath[u] = true;
        stack.push(u);
        g.markNode(u, path.size() == 1 ? "pivot" : "path");

        if (path.size() == g.size()) {
            if (!cycle) {
                return true;
            }
            for (int v : g.neighbors(u)) {
                if (v == path.get(0)) {
                    g.markEdge(u, v, "path"); // the edge back to the start closes the cycle
                    return true;
                }
            }
        } else {
            for (int v : g.neighbors(u)) {
                if (!onPath[v] && extend(v)) {
                    return true;
                }
            }
        }

        // A dead end: no way on from u reaches every node. Step back.
        stack.pop();
        onPath[u] = false;
        path.remove(path.size() - 1);
        g.markNode(u, "idle");
        if (!path.isEmpty()) {
            g.markEdge(path.get(path.size() - 1), u, "idle");
        }
        return false;
    }

    /** Return the nodes of a path that visits every node once (closing into a cycle if asked), or an empty list if there is none. */
    public List<Integer> find() {
        // A cycle passes through every node, so it may as well start at the first; a path may start anywhere.
        int starts = cycle ? 1 : g.size();
        for (int start = 0; start < starts; start++) {
            if (extend(start)) {
                for (int u : path) {
                    g.markNode(u, "done");
                }
                t.set("length", path.size());
                return path;
            }
        }
        t.note("Every start has been tried: there is no Hamiltonian " + (cycle ? "cycle" : "path"));
        return List.of();
    }

    public static void run(Json input, Tracer t) {
        new HamiltonianPath(t.graph("g", input.get("graph")), t, input.get("cycle").asBoolean()).find();
    }
}
