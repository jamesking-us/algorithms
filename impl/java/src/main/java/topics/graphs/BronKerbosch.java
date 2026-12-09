// Bron-Kerbosch with pivoting: list every maximal clique of an undirected graph.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.stream.Collectors;

/** The recursive search. Sets of nodes are lists in increasing node order. */
public final class BronKerbosch {
    private final TracedGraph g;
    private final Tracer t;
    private final TracedText found;
    private final boolean[][] adjacent;
    private final String[] shown; // the mark each node has on screen
    private final List<List<Integer>> cliques = new ArrayList<>();

    BronKerbosch(TracedGraph g, Tracer t, TracedText found) {
        this.g = g;
        this.t = t;
        this.found = found;
        this.adjacent = new boolean[g.size()][g.size()];
        for (TracedGraph.Edge e : g.edges()) {
            adjacent[e.u()][e.v()] = true;
            adjacent[e.v()][e.u()] = true;
        }
        this.shown = new String[g.size()];
        Arrays.fill(shown, "idle");
    }

    /** Colour the nodes of R, P and X and the pivot, changing only the marks that differ. */
    private void show(List<Integer> r, List<Integer> p, List<Integer> x, int pivot) {
        for (int v = 0; v < g.size(); v++) {
            String state;
            if (v == pivot) {
                state = "pivot";
            } else if (r.contains(v)) {
                state = "path";
            } else if (p.contains(v)) {
                state = "frontier";
            } else if (x.contains(v)) {
                state = "rejected";
            } else {
                state = "idle";
            }
            if (!shown[v].equals(state)) {
                shown[v] = state;
                g.markNode(v, state);
            }
        }
    }

    private String names(List<Integer> nodes) {
        return nodes.stream().map(g::label).collect(Collectors.joining(", ", "{", "}"));
    }

    /** The node of P or X with the most neighbours in P (the first in node order on a tie). */
    private int choosePivot(List<Integer> p, List<Integer> x) {
        List<Integer> candidates = new ArrayList<>(p);
        candidates.addAll(x);
        Collections.sort(candidates);
        int pivot = -1;
        int most = -1;
        for (int u : candidates) {
            int count = 0;
            for (int v : p) {
                if (adjacent[u][v]) {
                    count += 1;
                }
            }
            if (count > most) {
                pivot = u;
                most = count;
            }
        }
        return pivot;
    }

    /**
     * Report every maximal clique that contains all of R, some of P and none of X.
     *
     * <p>R is a clique; P holds the nodes that could extend it and X those that could too but whose cliques have all
     * been reported already.
     */
    void expand(List<Integer> r, List<Integer> p, List<Integer> x) {
        t.enter("expand", "R", names(r), "P", names(p), "X", names(x));
        if (p.isEmpty() && x.isEmpty()) {
            show(r, p, x, -1);
            cliques.add(new ArrayList<>(r));
            for (int v : r) {
                g.markNode(v, "done");
                shown[v] = "done";
            }
            found.append(r.stream().map(g::label).collect(Collectors.joining(",", "{", "} ")));
        } else if (p.isEmpty()) {
            show(r, p, x, -1); // everything that could extend R is in X: these cliques were reported already
        } else {
            int pivot = choosePivot(p, x);
            show(r, p, x, pivot);
            // Every maximal clique contains the pivot or one of its non-neighbours, so branching on those is enough.
            List<Integer> branches = p.stream().filter(c -> !adjacent[pivot][c]).toList();
            for (int v : branches) {
                List<Integer> nextR = new ArrayList<>(r);
                nextR.add(v);
                Collections.sort(nextR);
                List<Integer> nextP = p.stream().filter(w -> adjacent[v][w]).toList();
                List<Integer> nextX = x.stream().filter(w -> adjacent[v][w]).toList();
                expand(nextR, nextP, nextX);
                p = p.stream().filter(w -> w != v).toList();
                List<Integer> grown = new ArrayList<>(x);
                grown.add(v);
                Collections.sort(grown);
                x = grown;
                show(r, p, x, pivot);
            }
        }
        t.exit();
    }

    /** Return every maximal clique, each as a list of nodes in increasing order, in the order they are found. */
    public static List<List<Integer>> maximalCliques(TracedGraph g, Tracer t) {
        BronKerbosch finder = new BronKerbosch(g, t, t.text("cliques", ""));
        List<Integer> all = new ArrayList<>();
        for (int v = 0; v < g.size(); v++) {
            all.add(v);
        }
        finder.expand(List.of(), all, List.of());
        return finder.cliques;
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "In R (the clique)");
        t.legend("frontier", "In P (candidates)");
        t.legend("rejected", "In X (excluded)");
        t.legend("done", "Maximal clique");
        maximalCliques(t.graph("g", input.get("graph")), t);
    }
}
