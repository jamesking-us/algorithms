// The Viterbi algorithm: the most likely sequence of hidden states behind a sequence of observations.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Viterbi {
    private Viterbi() {}

    /** The cheapest sequence of states and what it costs. */
    public record Decoding(int cost, int[] path) {}

    /**
     * Return the cost of the cheapest sequence of states that explains the observations, and that sequence.
     * Every number in the model is a cost: the negative logarithm of a probability, scaled and rounded to a
     * whole number. Adding costs multiplies probabilities, so the cheapest sequence is the most likely one.
     * start[s] is the cost of beginning in state s, transition[r][s] of moving from r to s, and emission[s][o]
     * of seeing symbol o while in state s. There must be at least one observation.
     */
    public static Decoding viterbi(List<String> states, List<String> symbols, int[] start, int[][] transition,
            int[][] emission, int[] observations, Tracer t) {
        int n = states.size(), steps = observations.length;
        List<String> seen = new ArrayList<>();
        List<String> rowLabels = new ArrayList<>();
        List<String> colLabels = new ArrayList<>();
        for (int o : observations) {
            seen.add(symbols.get(o));
            colLabels.add(symbols.get(o).substring(0, 1));
        }
        t.set("observations", String.join(" ", seen));
        for (int s = 0; s < n; s++) {
            rowLabels.add(s + " " + states.get(s).charAt(0)); // tiles are narrow: a number and an initial
        }
        TracedGrid cost = t.table("cost", rowLabels, colLabels); // cost[s][k]: the cheapest way to be in state s at step k
        TracedGrid source = t.table("from", rowLabels, colLabels); // from[s][k]: the state before s on that cheapest way
        for (int s = 0; s < n; s++) {
            cost.set(s, 0, start[s] + emission[s][observations[0]]);
        }

        for (int k = 1; k < steps; k++) {
            for (int s = 0; s < n; s++) {
                int best = -1, bestFrom = 0;
                for (int r = 0; r < n; r++) { // the cheapest way to arrive in s: through which state r?
                    int arrive = cost.get(r, k - 1) + transition[r][s];
                    if (best == -1 || arrive < best) { // on a tie the earlier state stays
                        best = arrive;
                        bestFrom = r;
                    }
                }
                cost.set(s, k, best + emission[s][observations[k]]);
                source.set(s, k, bestFrom);
            }
        }

        // The cheapest cell of the last column ends the best sequence.
        int last = 0;
        int total = cost.get(0, steps - 1);
        for (int s = 1; s < n; s++) {
            int ending = cost.get(s, steps - 1);
            if (ending < total) {
                last = s;
                total = ending;
            }
        }
        t.set("total cost", total);

        // Walk back along the from-table: each cell names the state before it.
        int[] path = new int[steps];
        List<String> names = new ArrayList<>();
        int state = last;
        for (int k = steps - 1; k >= 0; k--) {
            path[k] = state;
            names.add(0, states.get(state));
            cost.mark(state, k, "path");
            if (k > 0) {
                state = source.get(state, k);
            }
        }
        t.set("states", String.join(" ", names));
        return new Decoding(total, path);
    }

    private static List<String> strings(Json list) {
        List<String> out = new ArrayList<>();
        for (Json item : list.asList()) {
            out.add(item.asString());
        }
        return out;
    }

    private static int[][] matrix(Json rows) {
        int[][] out = new int[rows.size()][];
        for (int r = 0; r < rows.size(); r++) {
            out[r] = rows.get(r).asIntArray();
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        viterbi(strings(input.get("states")), strings(input.get("symbols")), input.get("start").asIntArray(),
                matrix(input.get("transition")), matrix(input.get("emission")), input.get("observations").asIntArray(), t);
    }
}
