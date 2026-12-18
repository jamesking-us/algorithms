// Mixture-of-experts routing: a layer holds several expert networks, and a small gate scores every
// expert for every token. Each token is sent only to its two best experts, whose gate weights are
// renormalised to add up to 1. If the gate favours one expert that expert does almost all the work;
// a capacity limit sends the overflow to each token's next choice and evens the load.
//
// The gate scores are given in the input and the experts themselves are not run: the routing is the
// real mechanism, the numbers are made up.
package topics.languagemodels;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MixtureOfExperts {
    public static final int TOP = 2; // experts per token

    private MixtureOfExperts() {}

    /** The experts from highest gate score to lowest; equal scores keep their order. */
    public static List<Integer> ranking(double[] scores) {
        List<Integer> order = new ArrayList<>();
        for (int e = 0; e < scores.length; e++) {
            int at = order.size();
            while (at > 0 && scores[order.get(at - 1)] < scores[e]) {
                at--;
            }
            order.add(at, e);
        }
        return order;
    }

    /** A softmax over the chosen experts only, in whole percent that add up to 100. */
    public static int[] weightsOf(double[] scores, List<Integer> chosen) {
        if (chosen.isEmpty()) {
            return new int[0];
        }
        double[] raised = new double[chosen.size()];
        for (int k = 0; k < raised.length; k++) {
            raised[k] = Fmath.exp(scores[chosen.get(k)] - scores[chosen.get(0)]);
        }
        double total = 0.0;
        for (double value : raised) {
            total += value;
        }
        int[] percent = new int[raised.length];
        int sum = 0;
        for (int k = 0; k < raised.length; k++) {
            percent[k] = (int) Math.floor(raised[k] / total * 100.0 + 0.5);
            sum += percent[k];
        }
        percent[0] += 100 - sum; // rounding may leave the sum one off: the best expert absorbs it
        return percent;
    }

    /** Send each token, in order, to its best experts that still have room. Returns each token's experts. */
    public static List<List<Integer>> route(TracedGrid gate, List<String> names, int capacity,
            TracedGrid weights, TracedArray load, Tracer t) {
        int tokens = gate.rows();
        int experts = gate.cols();
        int[] counts = new int[experts];
        List<List<Integer>> routes = new ArrayList<>();
        int moved = 0;
        int dropped = 0;
        for (int i = 0; i < tokens; i++) {
            t.set("token", names.get(i));
            double[] scores = new double[experts];
            for (int e = 0; e < experts; e++) {
                scores[e] = gate.realValue(i, e);
            }
            List<Integer> chosen = new ArrayList<>();
            boolean overflowed = false;
            for (int e : ranking(scores)) {
                if (chosen.size() == TOP) {
                    break;
                }
                if (capacity > 0 && counts[e] == capacity) {
                    gate.mark(i, e, "rejected"); // this expert is full: fall through to the next choice
                    overflowed = true;
                    continue;
                }
                chosen.add(e);
                gate.mark(i, e, overflowed ? "frontier" : "done");
                counts[e]++;
                load.set(e, counts[e]);
            }
            if (overflowed) {
                moved++;
                t.set("tokens moved to a later choice", moved);
            }
            if (chosen.size() < TOP) {
                dropped += TOP - chosen.size();
                t.set("places left unfilled", dropped);
            }
            int[] percent = weightsOf(scores, chosen);
            for (int k = 0; k < chosen.size(); k++) {
                weights.set(i, chosen.get(k), percent[k]);
            }
            routes.add(chosen);
        }
        return routes;
    }

    private static List<String> labels(Json gate, String key) {
        List<String> labels = new ArrayList<>();
        for (Json label : gate.get(key).asList()) {
            labels.add(label.asString());
        }
        return labels;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "One of the token's two best experts");
        t.legend("rejected", "Expert full");
        t.legend("frontier", "A later choice, taken after an overflow");
        t.legend("pivot", "Busiest expert");
        TracedGrid gate = t.grid("gate scores", input.get("gate"));
        List<String> tokens = labels(input.get("gate"), "row_labels");
        List<String> experts = labels(input.get("gate"), "col_labels");
        TracedGrid weights = t.table("weights in percent", tokens, experts);
        TracedArray load = t.array("tokens per expert", new int[experts.size()]);
        int capacity = input.get("capacity").asInt();
        if (capacity > 0) {
            t.set("capacity per expert", capacity);
        }
        List<List<Integer>> routes = route(gate, tokens, capacity, weights, load, t);
        int busiest = 0;
        for (int e = 0; e < experts.size(); e++) {
            if (load.peek(e) > load.peek(busiest)) {
                busiest = e;
            }
        }
        int slots = 0;
        for (List<Integer> chosen : routes) {
            slots += chosen.size();
        }
        if (load.peek(busiest) * experts.size() > slots) {
            load.mark(busiest, "pivot");
        }
        String more = slots % experts.size() == 0 ? "" : " or " + (slots / experts.size() + 1);
        t.note(experts.get(busiest) + " handles " + load.peek(busiest) + " of the " + slots + " token-expert pairs; "
                + "an even split would give each expert " + slots / experts.size() + more);
    }
}
