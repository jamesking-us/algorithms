// Borůvka's algorithm: in every round, each component of the forest takes its cheapest edge to another component.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Boruvka {
    private Boruvka() {}

    /** The edges of a minimum spanning forest, in the order they were added, and the number of rounds. */
    public record Result(List<TracedGraph.Edge> chosen, int rounds) {}

    /** Return the edges of a minimum spanning forest, in the order they were added, and the number of rounds. */
    public static Result spanningForest(TracedGraph g, Tracer t) {
        List<TracedGraph.Edge> edges = g.edges();
        int[] leader = new int[g.size()]; // union-find: follow leader[] upwards to reach a component's root
        int[] size = new int[g.size()];
        for (int x = 0; x < g.size(); x++) {
            leader[x] = x;
            size[x] = 1;
        }
        boolean[] settled = new boolean[edges.size()]; // in the forest, or known to have both ends in one component
        List<TracedGraph.Edge> chosen = new ArrayList<>();
        double total = 0;
        int components = g.size();
        int rounds = 0;
        t.set("components", components);

        while (components > 1) {
            rounds++;
            t.set("round", rounds);
            int[] cheapest = new int[g.size()]; // for each component's root, its cheapest edge out so far
            Arrays.fill(cheapest, -1);
            int[] picks = new int[edges.size()]; // how many components have each edge as their cheapest
            for (int k = 0; k < edges.size(); k++) {
                if (settled[k]) {
                    continue;
                }
                TracedGraph.Edge edge = edges.get(k);
                g.inspect(edge.u(), edge.v());
                int rootU = find(leader, edge.u());
                int rootV = find(leader, edge.v());
                if (rootU == rootV) {
                    settled[k] = true;
                    g.markEdge(edge.u(), edge.v(), "rejected"); // both ends are in one component now: never useful again
                    continue;
                }
                for (int root : new int[] {rootU, rootV}) {
                    int best = cheapest[root];
                    // Edges come in input order, so on equal weights the earlier edge stays: every component breaks ties alike.
                    if (best == -1 || edge.weight() < edges.get(best).weight()) {
                        if (best != -1) {
                            picks[best]--;
                            if (picks[best] == 0) {
                                g.markEdge(edges.get(best).u(), edges.get(best).v(), "idle");
                            }
                        }
                        cheapest[root] = k;
                        picks[k]++;
                        if (picks[k] == 1) {
                            g.markEdge(edge.u(), edge.v(), "frontier");
                        }
                    }
                }
            }

            if (Arrays.stream(cheapest).allMatch(best -> best == -1)) {
                t.note("No edge leaves any component: the graph is in " + components
                        + " pieces, and each now has a spanning tree");
                break;
            }
            for (int root = 0; root < g.size(); root++) {
                int k = cheapest[root];
                if (k == -1) {
                    continue;
                }
                TracedGraph.Edge edge = edges.get(k);
                int rootU = find(leader, edge.u());
                int rootV = find(leader, edge.v());
                if (rootU == rootV) {
                    continue; // the component at the other end picked this edge too, and it is already in
                }
                union(leader, size, rootU, rootV);
                settled[k] = true;
                chosen.add(edge);
                g.markEdge(edge.u(), edge.v(), "tree");
                total += edge.weight();
                t.set("total weight", total);
                components--;
                t.set("components", components);
            }
        }
        return new Result(chosen, rounds);
    }

    /** Return the root of x's tree, pointing everything on the way straight at it. */
    private static int find(int[] leader, int x) {
        if (leader[x] != x) {
            leader[x] = find(leader, leader[x]);
        }
        return leader[x];
    }

    /** Join the trees rooted at a and b, hanging the smaller under the larger. */
    private static void union(int[] leader, int[] size, int a, int b) {
        if (size[a] < size[b]) {
            int swap = a;
            a = b;
            b = swap;
        }
        leader[b] = a;
        size[a] += size[b];
    }

    public static void run(Json input, Tracer t) {
        spanningForest(t.graph("g", input.get("graph")), t);
    }
}
