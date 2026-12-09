// Stable matching (Gale-Shapley): free proposers propose in order of preference, and each receiver keeps the best offer so far.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class StableMatching {
    private StableMatching() {}

    /** Each proposer's receiver (0 to n - 1) and the number of proposals. */
    public record Result(List<Integer> matched, int proposals) {}

    /**
     * Proposers are nodes 0 to n - 1 of the graph and receivers nodes n to 2n - 1.
     *
     * <p>proposerRanks[p][r] is how proposer p ranks receiver r (1 is the favourite), and
     * receiverRanks[r][p] how receiver r ranks proposer p. Both are tables on screen.
     */
    private static final class Matchmaking {
        private final TracedGraph g;
        private final Tracer t;
        private final int n;
        private final TracedGrid proposerRanks;
        private final TracedGrid receiverRanks;
        private final int[][] choices;
        private final int[] nextChoice; // how far down their list each proposer has gone
        private final int[] partner; // the node each node is engaged to, or -1

        Matchmaking(TracedGraph g, Tracer t, TracedGrid proposerRanks, TracedGrid receiverRanks) {
            this.g = g;
            this.t = t;
            this.n = g.size() / 2;
            this.proposerRanks = proposerRanks;
            this.receiverRanks = receiverRanks;
            // Each proposer's receivers, favourite first, read off their row of the table.
            choices = new int[n][n];
            for (int p = 0; p < n; p++) {
                for (int r = 0; r < n; r++) {
                    choices[p][proposerRanks.value(p, r) - 1] = r;
                }
            }
            nextChoice = new int[n];
            partner = new int[g.size()];
            Arrays.fill(partner, -1);
        }

        /** Propose until everyone is engaged. Returns each proposer's receiver (0 to n - 1) and the number of proposals. */
        Result run() {
            TracedQueue free = t.queue("free", "g");
            for (int p = 0; p < n; p++) {
                free.push(p);
            }
            int proposals = 0;
            while (!free.isEmpty()) {
                int p = free.pop();
                int r = choices[p][nextChoice[p]]; // the best receiver p has not yet proposed to
                nextChoice[p]++;
                int receiver = n + r;
                int rank = proposerRanks.get(p, r);
                g.inspect(p, receiver);
                proposals++;
                t.set("proposals", proposals);
                int offer = receiverRanks.get(r, p);
                int current = partner[receiver];
                if (current == -1) {
                    engage(p, r, rank, offer);
                    continue;
                }
                int held = receiverRanks.get(r, current);
                if (offer < held) {
                    // The receiver trades up; the proposer left behind is free again and will try their next choice.
                    partner[current] = -1;
                    g.markEdge(current, receiver, "rejected");
                    proposerRanks.mark(current, r, "rejected");
                    g.markNode(current, "idle");
                    g.clearValue(current);
                    free.push(current);
                    engage(p, r, rank, offer);
                } else {
                    g.markEdge(p, receiver, "rejected");
                    proposerRanks.mark(p, r, "rejected");
                    free.push(p);
                }
            }
            return new Result(finish(), proposals);
        }

        /** Proposer p and receiver r are engaged, for now. Each node shows how it ranks its partner. */
        private void engage(int p, int r, int rank, int offer) {
            int receiver = n + r;
            partner[p] = receiver;
            partner[receiver] = p;
            g.markEdge(p, receiver, "frontier");
            g.markNode(p, "visited");
            g.markNode(receiver, "visited");
            g.setValue(p, rank);
            g.setValue(receiver, offer);
        }

        /** Make the engagements final, and add up how each side ranks its partners. */
        private List<Integer> finish() {
            int proposerTotal = 0;
            int receiverTotal = 0;
            List<Integer> matched = new ArrayList<>();
            for (int p = 0; p < n; p++) {
                int r = partner[p] - n;
                matched.add(r);
                g.markEdge(p, n + r, "path");
                proposerRanks.mark(p, r, "done");
                receiverRanks.mark(r, p, "done");
                g.markNode(p, "done");
                g.markNode(n + r, "done");
                proposerTotal += proposerRanks.value(p, r);
                receiverTotal += receiverRanks.value(r, p);
            }
            t.set("proposers' ranks added up", proposerTotal);
            t.set("receivers' ranks added up", receiverTotal);
            return matched;
        }
    }

    /** Return each proposer's partner (0 to n - 1) in the proposer-optimal stable matching, and the number of proposals. */
    public static Result match(TracedGraph g, Tracer t, TracedGrid proposerRanks, TracedGrid receiverRanks) {
        return new Matchmaking(g, t, proposerRanks, receiverRanks).run();
    }

    public static void run(Json input, Tracer t) {
        TracedGraph g = t.graph("g", input.get("graph"));
        TracedGrid proposerRanks = t.grid("proposer ranks", input.get("proposer_ranks"));
        TracedGrid receiverRanks = t.grid("receiver ranks", input.get("receiver_ranks"));
        match(g, t, proposerRanks, receiverRanks);
    }
}
