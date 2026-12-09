// Hopcroft-Karp: a largest matching in a bipartite graph, growing along many shortest augmenting paths per phase.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * A bipartite graph whose first {@code left} nodes are the left side, and a matching in it.
 * Every edge joins a left node to a right node. The matching starts empty.
 */
public final class HopcroftKarpMatching {
    private final TracedGraph g;
    private final Tracer t;
    private final int left;
    private final List<List<Integer>> adj = new ArrayList<>(); // the right nodes beside each left node
    private final int[] mate; // the node each node is matched with, or -1 if it is free
    private final int[] layer; // the node's layer in this phase, or -1 if it has none or is used up
    private int size;

    public HopcroftKarpMatching(TracedGraph g, Tracer t, int left) {
        this.g = g;
        this.t = t;
        this.left = left;
        for (int u = 0; u < left; u++) {
            adj.add(new ArrayList<>());
        }
        for (TracedGraph.Edge edge : g.edges()) {
            adj.get(Math.min(edge.u(), edge.v())).add(Math.max(edge.u(), edge.v()));
        }
        mate = new int[g.size()];
        Arrays.fill(mate, -1);
        layer = new int[g.size()];
        Arrays.fill(layer, -1);
    }

    /** The node each node is matched with, or -1 if it is free. */
    public int[] mate() {
        return mate;
    }

    /**
     * Breadth-first search from every free left node at once. It goes right along edges outside the
     * matching and comes back left along edges in it, one layer at a time, and stops at the first
     * layer that holds a free right node. Returns whether there is one: if so, the layers contain
     * every shortest augmenting path.
     */
    private boolean findLayers() {
        int n = g.size();
        boolean[] shown = new boolean[n];
        for (int x = 0; x < n; x++) {
            shown[x] = layer[x] != -1;
        }
        Arrays.fill(layer, -1);
        List<Integer> frontier = new ArrayList<>();
        for (int u = 0; u < left; u++) {
            if (mate[u] == -1) {
                layer[u] = 0;
                g.setValue(u, 0);
                frontier.add(u);
            }
        }

        boolean found = false;
        int depth = 0;
        while (!frontier.isEmpty() && !found) {
            List<Integer> reached = new ArrayList<>(); // the matched right nodes of the next layer
            for (int u : frontier) {
                for (int v : adj.get(u)) {
                    if (layer[v] == -1) {
                        g.inspect(u, v);
                        layer[v] = depth + 1;
                        g.setValue(v, depth + 1);
                        if (mate[v] == -1) {
                            found = true;
                        } else {
                            reached.add(v);
                        }
                    }
                }
            }
            frontier = new ArrayList<>();
            if (!found) {
                for (int v : reached) {
                    int u = mate[v]; // the only way on from a matched right node is back along its matched edge
                    g.inspect(v, u);
                    layer[u] = depth + 2;
                    g.setValue(u, depth + 2);
                    frontier.add(u);
                }
            }
            depth += 2;
        }

        for (int x = 0; x < n; x++) {
            if (shown[x] && layer[x] == -1) {
                g.clearValue(x);
            }
        }
        return found;
    }

    /** Take x out of the layers: no other path of this phase may pass through it. */
    private void use(int x) {
        layer[x] = -1;
        g.clearValue(x);
    }

    /**
     * Depth-first search from left node u for a free right node, gaining one layer at every step.
     * On the way back, every edge of the path changes sides: u takes the right node it stepped to,
     * and that node's old partner has already taken another.
     */
    private boolean augment(int u) {
        t.enter("augment", "node", g.label(u));
        for (int v : adj.get(u)) {
            if (layer[v] == layer[u] + 1) {
                g.markEdge(u, v, "tree");
                int partner = mate[v];
                if (partner == -1) {
                    g.markNode(v, "done"); // a free right node: the path ends here
                }
                // A matched right node leads on only along its matched edge, and only to the next layer.
                if (partner == -1 || (layer[partner] == layer[v] + 1 && augment(partner))) {
                    if (partner != -1) {
                        g.markEdge(partner, v, "idle"); // no longer in the matching
                    }
                    mate[u] = v;
                    mate[v] = u;
                    g.markEdge(u, v, "path");
                    use(v);
                    use(u);
                    t.exit();
                    return true;
                }
                g.markEdge(u, v, "idle");
                use(v); // nothing beyond v: no later search needs to try it
            }
        }
        use(u);
        t.exit();
        return false;
    }

    /** Run phases until no augmenting path is left. Returns the number of phases. */
    public int grow() {
        int phases = 0;
        t.set("matched", 0);
        while (findLayers()) {
            phases++;
            t.set("phase", phases);
            for (int u = 0; u < left; u++) {
                if (mate[u] == -1 && augment(u)) {
                    g.markNode(u, "done");
                    size++;
                    t.set("matched", size);
                }
            }
        }
        return phases;
    }

    /**
     * Say why the matching cannot grow. Returns the left nodes the last search reached. If some left
     * node is free, those nodes have fewer neighbours than there are of them.
     */
    public List<Integer> explain() {
        List<Integer> crowd = new ArrayList<>();
        for (int u = 0; u < left; u++) {
            if (layer[u] != -1) {
                crowd.add(u);
            }
        }
        if (crowd.isEmpty()) {
            if (2 * left == g.size()) {
                t.note("Every node is matched: the matching is perfect");
            } else {
                t.note("Every left node is matched, so no larger matching exists");
            }
            return crowd;
        }
        List<Integer> beside = new ArrayList<>();
        for (int v = left; v < g.size(); v++) {
            if (layer[v] != -1) {
                beside.add(v);
            }
        }
        for (int u : crowd) {
            g.markNode(u, "target");
        }
        t.note("No free right node can be reached, so no larger matching exists. On the left, " + names(crowd)
                + " can be matched only with " + names(beside) + ": " + crowd.size() + " into " + beside.size()
                + " does not go");
        return crowd;
    }

    /** The labels of the nodes as a phrase: "a", "a and b", "a, b and c"; "nothing" if there are none. */
    private String names(List<Integer> nodes) {
        if (nodes.isEmpty()) {
            return "nothing";
        }
        StringBuilder text = new StringBuilder(g.label(nodes.get(0)));
        for (int k = 1; k < nodes.size(); k++) {
            text.append(k + 1 == nodes.size() ? " and " : ", ").append(g.label(nodes.get(k)));
        }
        return text.toString();
    }

    public static void run(Json input, Tracer t) {
        HopcroftKarpMatching matching = new HopcroftKarpMatching(t.graph("g", input.get("graph")), t, input.get("left").asInt());
        matching.grow();
        matching.explain();
    }
}
