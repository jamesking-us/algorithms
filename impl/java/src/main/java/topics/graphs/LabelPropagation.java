// Label propagation: every node keeps taking the label most common among its neighbours, until the labels settle into communities.
package topics.graphs;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LabelPropagation {
    private LabelPropagation() {}

    static final int MAX_ROUNDS = 10;
    // How the communities are coloured at the end.
    private static final String[] COLOURS = {"done", "path", "visited", "pivot", "frontier", "target"};

    /** The labels that the most neighbours of u carry, smallest first. Empty if u has no neighbours. */
    static List<Integer> mostCommon(TracedGraph g, int[] label, int u) {
        int[] count = new int[g.size()];
        for (int v : g.neighbors(u)) {
            count[label[v]]++;
        }
        int best = 0;
        for (int c : count) {
            best = Math.max(best, c);
        }
        List<Integer> result = new ArrayList<>();
        for (int l = 0; l < g.size(); l++) {
            if (best > 0 && count[l] == best) {
                result.add(l);
            }
        }
        return result;
    }

    /** Whether every node already carries one of the labels most common among its neighbours. Untraced. */
    static boolean settled(TracedGraph g, int[] label) {
        for (int u = 0; u < g.size(); u++) {
            int[] count = new int[g.size()];
            for (TracedGraph.Edge e : g.edges()) {
                if (e.u() == u) {
                    count[label[e.v()]]++;
                } else if (e.v() == u) {
                    count[label[e.u()]]++;
                }
            }
            int best = 0;
            for (int c : count) {
                best = Math.max(best, c);
            }
            if (best > 0 && count[label[u]] < best) {
                return false;
            }
        }
        return true;
    }

    /** Return a community label for every node of an undirected graph: the number of the node it came from. */
    public static int[] labelPropagation(TracedGraph g, Tracer t, Prng prng) {
        int n = g.size();
        int[] label = new int[n]; // every node starts in a community of its own
        for (int v = 0; v < n; v++) {
            label[v] = v;
            g.setValue(v, v);
        }
        List<TracedGraph.Edge> edges = g.edges();
        boolean[] inside = new boolean[edges.size()]; // which edges are shown as joining two nodes of one community
        List<Integer> order = new ArrayList<>();
        for (int v = 0; v < n; v++) {
            order.add(v);
        }
        boolean stable = false;
        for (int round = 1; round <= MAX_ROUNDS; round++) {
            t.set("round", round);
            prng.shuffle(order); // a fresh random order each round, so that no node always speaks last
            List<String> names = new ArrayList<>();
            for (int u : order) {
                names.add(g.label(u));
            }
            t.set("order", String.join(" ", names));
            for (int u : order) {
                g.markNode(u, "active");
                List<Integer> best = mostCommon(g, label, u);
                if (!best.isEmpty()) {
                    int choice = best.size() == 1 ? best.get(0) : best.get(prng.nextInt(best.size())); // a tie is settled at random
                    if (choice != label[u]) {
                        label[u] = choice;
                        g.setValue(u, choice);
                    }
                }
                g.markNode(u, "idle");
            }
            for (int k = 0; k < edges.size(); k++) {
                int u = edges.get(k).u(), v = edges.get(k).v();
                if (inside[k] != (label[u] == label[v])) {
                    inside[k] = label[u] == label[v];
                    g.markEdge(u, v, inside[k] ? "tree" : "idle");
                }
            }
            if (settled(g, label)) {
                t.note("After round " + round + " every node has a label that most of its neighbours share: stop");
                stable = true;
                break;
            }
        }
        if (!stable) {
            t.note("Still not settled after " + MAX_ROUNDS + " rounds: stop anyway");
        }
        colourCommunities(g, t, label);
        return label;
    }

    /** Give each community a colour, in order of its lowest-numbered node. */
    static void colourCommunities(TracedGraph g, Tracer t, int[] label) {
        List<Integer> seen = new ArrayList<>();
        for (int v = 0; v < g.size(); v++) {
            if (!seen.contains(label[v])) {
                seen.add(label[v]);
                if (seen.size() <= COLOURS.length) {
                    t.legend(COLOURS[seen.size() - 1], "Community " + seen.size());
                }
            }
            int k = seen.indexOf(label[v]);
            if (k < COLOURS.length) {
                g.markNode(v, COLOURS[k]);
            }
        }
        t.set("communities", seen.size());
    }

    public static void run(Json input, Tracer t) {
        t.legend("tree", "Inside a community");
        labelPropagation(t.graph("g", input.get("graph")), t, new Prng(input.get("seed").asLong()));
    }
}
