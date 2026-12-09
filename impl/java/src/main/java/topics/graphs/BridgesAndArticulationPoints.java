// Bridges and articulation points: one depth-first search finds every edge and node the graph cannot lose.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** A depth-first search that numbers nodes as it discovers them and tracks how high each subtree can climb. */
public final class BridgesAndArticulationPoints {
    private static final int DISC = 0; // the two rows of the table
    private static final int LOW = 1;

    private final TracedGraph g;
    private final Tracer t;
    private final TracedGrid times;
    private final int[] disc; // when each node was discovered, counting from 1; 0: not yet
    private final int[] low; // the earliest node its subtree reaches with at most one edge that leaves the tree
    private int clock;
    private final List<int[]> bridges = new ArrayList<>(); // {parent, child}, in the order they are proved
    private final boolean[] isCut;

    public BridgesAndArticulationPoints(TracedGraph g, Tracer t) {
        this.g = g;
        this.t = t;
        List<String> labels = new ArrayList<>();
        for (int u = 0; u < g.size(); u++) {
            labels.add(g.label(u));
        }
        this.times = t.table("times", List.of("disc", "low"), labels);
        this.disc = new int[g.size()];
        this.low = new int[g.size()];
        this.isCut = new boolean[g.size()];
    }

    /** Run the search from every node not reached yet, so that every piece of the graph is covered. */
    public void find() {
        t.set("bridges", 0);
        t.set("cut vertices", 0);
        for (int start = 0; start < g.size(); start++) {
            if (disc[start] == 0) {
                visit(start, -1);
            }
        }
    }

    public List<int[]> bridges() {
        return bridges;
    }

    public List<Integer> cutVertices() {
        List<Integer> nodes = new ArrayList<>();
        for (int u = 0; u < g.size(); u++) {
            if (isCut[u]) {
                nodes.add(u);
            }
        }
        return nodes;
    }

    private void setLow(int u, int time) {
        low[u] = time;
        times.set(LOW, u, time);
        g.setValue(u, time);
    }

    /** Explore everything reachable from u that is not discovered yet. `parent` is -1 at a root. */
    private void visit(int u, int parent) {
        t.enter("visit", "node", g.label(u));
        clock++;
        disc[u] = clock;
        times.set(DISC, u, clock);
        setLow(u, clock);
        g.markNode(u, "active");
        int children = 0;
        for (int v : g.neighbors(u)) {
            if (v == parent) {
                continue; // the edge we came down
            }
            if (disc[v] == 0) {
                children++;
                if (parent == -1 && children == 2) {
                    foundRootCut(u);
                }
                g.markEdge(u, v, "tree");
                visit(v, u);
                if (low[v] < low[u]) {
                    setLow(u, low[v]); // whatever v's subtree reaches, u's subtree reaches too
                }
                if (low[v] > disc[u]) {
                    foundBridge(u, v);
                }
                if (parent != -1 && low[v] >= disc[u] && !isCut[u]) {
                    foundCut(u, v);
                }
            } else if (disc[v] < disc[u]) {
                g.markEdge(u, v, "rejected"); // an edge back up to an ancestor: it closes a cycle
                if (disc[v] < low[u]) {
                    setLow(u, disc[v]);
                }
            }
        }
        if (!isCut[u]) {
            g.markNode(u, "visited");
        }
        t.exit();
    }

    private void foundBridge(int u, int v) {
        t.note("low[" + g.label(v) + "] = " + low[v] + " > disc[" + g.label(u) + "] = " + disc[u]
                + ": nothing under " + g.label(v) + " reaches " + g.label(u) + " or higher, so " + g.label(u)
                + " – " + g.label(v) + " is a bridge");
        bridges.add(new int[] {u, v});
        g.markEdge(u, v, "target");
        t.set("bridges", bridges.size());
    }

    private void foundCut(int u, int v) {
        t.note("low[" + g.label(v) + "] = " + low[v] + " ≥ disc[" + g.label(u) + "] = " + disc[u]
                + ": everything under " + g.label(v) + " hangs on " + g.label(u) + ", so " + g.label(u)
                + " is a cut vertex");
        markCut(u);
    }

    private void foundRootCut(int u) {
        t.note(g.label(u) + " is where the search began and it has a second subtree: only " + g.label(u)
                + " joins the two, so it is a cut vertex");
        markCut(u);
    }

    private void markCut(int u) {
        isCut[u] = true;
        g.markNode(u, "target");
        int count = 0;
        for (boolean cut : isCut) {
            if (cut) {
                count++;
            }
        }
        t.set("cut vertices", count);
    }

    public static void run(Json input, Tracer t) {
        new BridgesAndArticulationPoints(t.graph("g", input.get("graph")), t).find();
    }
}
