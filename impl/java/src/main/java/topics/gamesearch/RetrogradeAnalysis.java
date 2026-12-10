// Retrograde analysis: solve a game graph backwards from the end. A position where the player to
// move has no move is lost. Working back along the moves, a position with a move to a lost position
// is won, and a position whose every move leads to a won position is lost; a counter of the moves
// not yet known to lead to a won position finds those. Positions never labelled are draws: from them
// neither player can force a result, and play can go on for ever.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class RetrogradeAnalysis {
    private RetrogradeAnalysis() {}

    /** The outcome of a position for the player to move. */
    public enum Outcome { UNKNOWN, WON, LOST }

    /** The outcome of every position of the game graph {@code g}, whose edges are the moves. */
    public static Outcome[] solve(TracedGraph g, Tracer t) {
        int n = g.size();
        List<List<Integer>> predecessors = new ArrayList<>(); // the positions with a move to each one
        for (int u = 0; u < n; u++) {
            predecessors.add(new ArrayList<>());
        }
        int[] unresolved = new int[n]; // moves from each position not yet known to lead to a won position
        for (TracedGraph.Edge edge : g.edges()) {
            predecessors.get(edge.v()).add(edge.u());
            unresolved[edge.u()]++;
        }
        Outcome[] outcome = new Outcome[n];
        Arrays.fill(outcome, Outcome.UNKNOWN);
        TracedQueue resolved = t.queue("resolved", "game");
        for (int u = 0; u < n; u++) {
            g.setValue(u, unresolved[u]);
            if (unresolved[u] == 0) { // no move at all: the player to move has lost
                outcome[u] = Outcome.LOST;
                g.markNode(u, "rejected");
                resolved.push(u);
            }
        }
        while (!resolved.isEmpty()) {
            int v = resolved.pop();
            for (int u : predecessors.get(v)) {
                if (outcome[u] != Outcome.UNKNOWN) {
                    continue;
                }
                g.inspect(u, v);
                if (outcome[v] == Outcome.LOST) { // u can move to v and leave the opponent lost
                    outcome[u] = Outcome.WON;
                    g.markNode(u, "done");
                    g.markEdge(u, v, "path");
                    g.clearValue(u);
                    resolved.push(u);
                } else { // this move hands the opponent a win: one fewer move left to try
                    unresolved[u]--;
                    g.setValue(u, unresolved[u]);
                    if (unresolved[u] == 0) {
                        outcome[u] = Outcome.LOST;
                        g.markNode(u, "rejected");
                        resolved.push(u);
                    }
                }
            }
        }
        int draws = 0;
        for (int u = 0; u < n; u++) {
            if (outcome[u] == Outcome.UNKNOWN) {
                g.markNode(u, "frontier");
                draws++;
            }
        }
        if (draws > 0) {
            t.note(draws + " positions are never labelled: each keeps a move that avoids losing, so they are draws");
        } else {
            t.note("Every position is labelled won or lost: this game has no draws");
        }
        return outcome;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Won for the mover");
        t.legend("rejected", "Lost for the mover");
        t.legend("frontier", "Draw");
        t.legend("path", "Winning move");
        solve(t.graph("game", input.get("graph")), t);
    }
}
