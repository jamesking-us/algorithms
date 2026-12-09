// Tabu search for maximum cut: always take the best move, even a bad one, but do not undo a recent move.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TabuSearch {
    private static final String[] SIDES = {"visited", "target"}; // how each side of the cut is coloured
    private static final int GAIN = 0; // the table's columns
    private static final int TABU = 1;

    private final TracedGraph graph;
    private final TracedGrid moves; // one row per node: what moving it would gain, and until when it may not move
    private final TracedPlot chart;
    private final Tracer t;
    private final int[] tabuUntil; // node v may not move again before iteration tabuUntil[v] + 1
    final int[] side;
    int cut;
    int best;
    int[] bestSide;

    TabuSearch(TracedGraph graph, TracedGrid moves, TracedPlot chart, Tracer t, int[] side) {
        this.graph = graph;
        this.moves = moves;
        this.chart = chart;
        this.t = t;
        this.side = side.clone();
        this.tabuUntil = new int[graph.size()];
        this.cut = cutWeight(graph, this.side);
        this.best = cut;
        this.bestSide = this.side.clone();
    }

    /** The total weight of the edges whose ends are on different sides. */
    public static int cutWeight(TracedGraph graph, int[] side) {
        int total = 0;
        for (TracedGraph.Edge e : graph.edges()) {
            if (side[e.u()] != side[e.v()]) {
                total += (int) e.weight();
            }
        }
        return total;
    }

    /** How much the cut would grow if v changed sides: its uncut edges join the cut and its cut edges leave. */
    public static int gainOf(TracedGraph graph, int[] side, int v) {
        int gain = 0;
        for (TracedGraph.Edge e : graph.edges()) {
            if (e.u() == v || e.v() == v) {
                int other = e.u() == v ? e.v() : e.u();
                int w = (int) e.weight();
                gain += side[other] == side[v] ? w : -w;
            }
        }
        return gain;
    }

    /** The move with the largest gain that is not tabu, or that is tabu but would beat the best cut so far. */
    private int choose(int iteration) {
        int chosen = -1;
        int chosenGain = 0;
        for (int v = 0; v < graph.size(); v++) {
            int gain = moves.get(v, GAIN);
            boolean tabu = iteration <= tabuUntil[v];
            // Aspiration: a tabu move is allowed after all if it leads somewhere never reached before.
            boolean allowed = !tabu || cut + gain > best;
            if (allowed && (chosen < 0 || gain > chosenGain)) {
                chosen = v;
                chosenGain = gain;
            }
        }
        return chosen;
    }

    /** Move v to the other side, update the gains it changes and make moving it back tabu. */
    private void flip(int v, int iteration, int tenure) {
        cut += moves.value(v, GAIN);
        side[v] = 1 - side[v];
        graph.markNode(v, SIDES[side[v]]);
        moves.set(v, GAIN, -moves.value(v, GAIN));
        for (int u : graph.neighbors(v)) {
            int w = (int) graph.weight(v, u);
            // The edge u-v has just joined the cut or left it, and the gain of moving u changes by twice its weight.
            if (side[u] == side[v]) {
                graph.markEdge(v, u, "idle");
                moves.set(u, GAIN, moves.value(u, GAIN) + 2 * w);
            } else {
                graph.markEdge(v, u, "done");
                moves.set(u, GAIN, moves.value(u, GAIN) - 2 * w);
            }
        }
        if (tenure > 0) {
            tabuUntil[v] = iteration + tenure;
            moves.set(v, TABU, tabuUntil[v]);
            moves.mark(v, TABU, "rejected");
        }
    }

    /** Make {@code iterations} moves and return the sides of the best cut seen. */
    int[] search(int iterations, int tenure) {
        chart.add("cut", 0, cut);
        chart.add("best", 0, best);
        for (int iteration = 1; iteration <= iterations; iteration++) {
            t.set("iteration", iteration);
            int v = choose(iteration);
            if (v < 0) {
                t.note("Every node is tabu: no move is allowed this time");
            } else {
                if (iteration <= tabuUntil[v]) {
                    t.note("Moving " + graph.label(v) + " is tabu, but it beats the best cut so far: aspiration allows it");
                } else if (moves.value(v, GAIN) < 0) {
                    t.note("No move improves the cut. Take the least bad one: move " + graph.label(v));
                }
                flip(v, iteration, tenure);
                t.set("cut", cut);
            }
            // Moves made `tenure` iterations ago stop being tabu.
            for (int u = 0; u < graph.size(); u++) {
                if (tabuUntil[u] == iteration) {
                    moves.clear(u, TABU);
                    moves.mark(u, TABU, "idle");
                }
            }
            if (cut > best) {
                best = cut;
                bestSide = side.clone();
                t.set("best", best);
            }
            chart.add("cut", iteration, cut);
            chart.add("best", iteration, best);
        }
        return bestSide;
    }

    public static void run(Json input, Tracer t) {
        TracedGraph graph = t.graph("graph", input.get("graph"));
        t.legend("visited", "Side 1");
        t.legend("target", "Side 2");
        t.legend("done", "In the cut");
        t.legend("rejected", "Tabu");
        int n = graph.size();
        int[] side = input.get("start").asIntArray();
        for (int v = 0; v < n; v++) {
            graph.markNode(v, SIDES[side[v]]);
        }
        for (TracedGraph.Edge e : graph.edges()) {
            if (side[e.u()] != side[e.v()]) {
                graph.markEdge(e.u(), e.v(), "done");
            }
        }
        List<String> labels = new ArrayList<>();
        for (int v = 0; v < n; v++) {
            labels.add(graph.label(v));
        }
        TracedGrid moves = t.table("moves", labels, List.of("gain", "tabu until"));
        for (int v = 0; v < n; v++) {
            moves.set(v, GAIN, gainOf(graph, side, v));
        }
        TracedPlot chart = t.plot("cut weight", List.of("cut", "best"), "iteration", "weight");
        TabuSearch search = new TabuSearch(graph, moves, chart, t, side);
        t.set("cut", search.cut);
        t.set("best", search.best);
        int[] bestSide = search.search(input.get("iterations").asInt(), input.get("tenure").asInt());

        if (search.cut < search.best) {
            t.note("Return to the best cut seen");
            for (int v = 0; v < n; v++) {
                if (bestSide[v] != search.side[v]) {
                    graph.markNode(v, SIDES[bestSide[v]]);
                }
            }
            for (TracedGraph.Edge e : graph.edges()) {
                boolean wasCut = bestSide[e.u()] != bestSide[e.v()];
                if (wasCut != (search.side[e.u()] != search.side[e.v()])) {
                    graph.markEdge(e.u(), e.v(), wasCut ? "done" : "idle");
                }
            }
        }
        t.set("cut", search.best);
    }
}
