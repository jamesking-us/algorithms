// Belief propagation (sum-product): find the marginal probability of every variable of a graphical model
// by passing messages along its edges. A message from i to j says, for each value of j, how well that value
// fits everything on i's side of the edge. On a tree two sweeps give the exact marginals; on a graph with a
// loop the same updates are simply repeated, and the answer is an approximation.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Binary variables, each with its own evidence (a weight for 0 and for 1), and a table on every
 * edge giving a weight to each pair of values of its two ends. The probability of a full assignment
 * is proportional to the product of all those weights.
 */
public final class BeliefPropagation {
    final TracedGraph graph;
    final double[][] evidence;
    final int count;
    private final int[][] ends;
    private final double[][][] table; // table[e][value of first end][value of second end]
    final int[] source;
    final int[] target;
    double[][] message;
    private final List<List<Integer>> incoming = new ArrayList<>(); // the messages that arrive at each variable

    BeliefPropagation(Json evidenceList, Json edges, TracedGraph graph) {
        this.graph = graph;
        List<Json> pairs = evidenceList.asList();
        evidence = new double[pairs.size()][];
        for (int i = 0; i < evidence.length; i++) {
            evidence[i] = reals(pairs.get(i));
        }
        count = evidence.length;
        List<Json> list = edges.asList();
        ends = new int[list.size()][];
        table = new double[list.size()][][];
        // Each edge carries two messages. Message 2e goes from its first end to its second, 2e + 1 back.
        source = new int[2 * ends.length];
        target = new int[2 * ends.length];
        for (int e = 0; e < ends.length; e++) {
            Json edge = list.get(e);
            ends[e] = new int[] {edge.get(0).asInt(), edge.get(1).asInt()};
            table[e] = new double[][] {reals(edge.get(2).get(0)), reals(edge.get(2).get(1))};
            source[2 * e] = ends[e][0];
            target[2 * e] = ends[e][1];
            source[2 * e + 1] = ends[e][1];
            target[2 * e + 1] = ends[e][0];
        }
        message = new double[source.length][];
        for (int m = 0; m < message.length; m++) {
            message[m] = new double[] {0.5, 0.5};
        }
        for (int i = 0; i < count; i++) {
            incoming.add(new ArrayList<>());
        }
        for (int m = 0; m < source.length; m++) {
            incoming.get(target[m]).add(m);
        }
    }

    private static double[] reals(Json list) {
        List<Json> items = list.asList();
        double[] values = new double[items.size()];
        for (int k = 0; k < values.length; k++) {
            values[k] = items.get(k).asDouble();
        }
        return values;
    }

    static double[] normalised(double[] weights) {
        double total = weights[0] + weights[1];
        return new double[] {weights[0] / total, weights[1] / total};
    }

    /** A probability as text with two decimals, the same in every language. */
    static String twoPlaces(double p) {
        int hundredths = (int) (p * 100.0 + 0.5);
        return hundredths / 100 + "." + hundredths / 10 % 10 + hundredths % 10;
    }

    /** A probability rounded to three decimals, for showing. */
    static double threePlaces(double p) {
        return (int) (p * 1000.0 + 0.5) / 1000.0;
    }

    /** A probability as text with three decimals and no leading zero, short enough for a table cell. */
    static String cellText(double p) {
        int thousandths = (int) (p * 1000.0 + 0.5);
        if (thousandths >= 1000) {
            return "1";
        }
        return "." + thousandths / 100 + thousandths / 10 % 10 + thousandths % 10;
    }

    /** The edge's weight for the sender of message m having one value and the receiver another. */
    private double compatibility(int m, int fromValue, int toValue) {
        double[][] weights = table[m / 2];
        return m % 2 == 0 ? weights[fromValue][toValue] : weights[toValue][fromValue];
    }

    /**
     * Message m worked out from the messages given. For each value of the receiver: sum, over
     * the sender's values, of the sender's evidence, times the edge's weight, times every message
     * the sender has received except the one from the receiver.
     */
    double[] computed(int m, double[][] messages) {
        int i = source[m];
        double[] result = {0.0, 0.0};
        for (int toValue = 0; toValue < 2; toValue++) {
            for (int fromValue = 0; fromValue < 2; fromValue++) {
                double product = evidence[i][fromValue] * compatibility(m, fromValue, toValue);
                for (int other : incoming.get(i)) {
                    if (other != (m ^ 1)) { // m ^ 1 is the message coming back along the same edge
                        product *= messages[other][fromValue];
                    }
                }
                result[toValue] += product;
            }
        }
        return normalised(result);
    }

    /** A variable's marginal as the messages have it: its evidence times every incoming message. */
    double[] belief(int i) {
        double[] weights = {evidence[i][0], evidence[i][1]};
        for (int m : incoming.get(i)) {
            weights[0] *= message[m][0];
            weights[1] *= message[m][1];
        }
        return normalised(weights);
    }

    /** Compute one message from the current ones and show it on its edge. */
    private void send(int m) {
        message[m] = computed(m, message);
        graph.labelEdge(source[m], target[m], twoPlaces(message[m][1]));
    }

    void showBeliefs() {
        for (int i = 0; i < count; i++) {
            graph.setValue(i, threePlaces(belief(i)[1]));
        }
    }

    /** Whether the graph is connected and has no loop: one edge fewer than it has variables. */
    boolean isTree() {
        if (ends.length != count - 1) {
            return false;
        }
        boolean[] reached = new boolean[count];
        reached[0] = true;
        List<Integer> stack = new ArrayList<>(List.of(0));
        while (!stack.isEmpty()) {
            int i = stack.remove(stack.size() - 1);
            for (int m : incoming.get(i)) {
                if (!reached[source[m]]) {
                    reached[source[m]] = true;
                    stack.add(source[m]);
                }
            }
        }
        for (boolean seen : reached) {
            if (!seen) {
                return false;
            }
        }
        return true;
    }

    /**
     * The first sweep: every variable below i sends towards i, then i sends towards the root.
     * `towards` is the message i sends upwards, or -1 at the root.
     */
    void collect(int i, int towards) {
        for (int m : incoming.get(i)) {
            if (towards == -1 || m != (towards ^ 1)) { // not the message from above
                collect(source[m], m);
            }
        }
        if (towards != -1) {
            send(towards);
            graph.markEdge(source[towards], target[towards], "path");
        }
    }

    /**
     * The second sweep: i sends to every variable below it, and they pass it on downwards.
     * `towards` is the message i sent upwards in the first sweep, or -1 at the root.
     */
    void distribute(int i, int towards) {
        for (int m : incoming.get(i)) {
            if (towards == -1 || m != (towards ^ 1)) {
                int down = m ^ 1; // the answer to the message that came up this edge
                send(down);
                graph.markEdge(i, target[down], "path");
                distribute(target[down], m);
            }
        }
    }

    /** The true probability that each variable is 1, by adding up all 2^n assignments. */
    double[] exact() {
        double total = 0.0;
        double[] ones = new double[count];
        for (int assignment = 0; assignment < 1 << count; assignment++) {
            double weight = 1.0;
            for (int i = 0; i < count; i++) {
                weight *= evidence[i][(assignment >> i) & 1];
            }
            for (int e = 0; e < ends.length; e++) {
                weight *= table[e][(assignment >> ends[e][0]) & 1][(assignment >> ends[e][1]) & 1];
            }
            total += weight;
            for (int i = 0; i < count; i++) {
                if (((assignment >> i) & 1) == 1) {
                    ones[i] += weight;
                }
            }
        }
        for (int i = 0; i < count; i++) {
            ones[i] = ones[i] / total;
        }
        return ones;
    }

    /**
     * Repeat the message update on every edge, all messages at once from the round before, until
     * no message moves by more than `tolerance`. Returns the rounds run, or -1 if it never settled.
     */
    static int loopy(BeliefPropagation model, int maxRounds, double tolerance, int watch, double truth, Tracer t) {
        TracedPlot chart = t.plot("belief", List.of("loopy belief", "exact"), "round",
                "P(" + model.graph.label(watch) + " = 1)");
        chart.add("loopy belief", 0, model.belief(watch)[1]);
        chart.add("exact", 0, truth);
        for (int round = 1; round <= maxRounds; round++) {
            t.set("round", round);
            double[][] fresh = new double[model.message.length][];
            for (int m = 0; m < fresh.length; m++) {
                fresh[m] = model.computed(m, model.message);
            }
            double change = 0.0;
            for (int m = 0; m < fresh.length; m++) {
                double moved = fresh[m][1] - model.message[m][1];
                if (moved < 0.0) {
                    moved = -moved;
                }
                if (moved > change) {
                    change = moved;
                }
                String text = twoPlaces(fresh[m][1]);
                if (round == 1 || !text.equals(twoPlaces(model.message[m][1]))) {
                    model.graph.labelEdge(model.source[m], model.target[m], text);
                }
            }
            model.message = fresh;
            model.showBeliefs();
            chart.add("loopy belief", round, model.belief(watch)[1]);
            chart.add("exact", round, truth);
            if (change < tolerance) {
                return round;
            }
        }
        return -1;
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Message sent");
        t.legend("done", "Agrees with the exact answer");
        t.legend("target", "Differs from the exact answer");
        List<String> names = new ArrayList<>();
        List<String> nodes = new ArrayList<>();
        for (Json variable : input.get("variables").asList()) {
            names.add(variable.get("label").asString());
            nodes.add("{\"label\": \"" + variable.get("label").asString() + "\", \"x\": " + variable.get("x").asDouble()
                    + ", \"y\": " + variable.get("y").asDouble() + "}");
        }
        List<String> arcs = new ArrayList<>();
        for (Json edge : input.get("edges").asList()) {
            arcs.add("[" + edge.get(0).asInt() + ", " + edge.get(1).asInt() + "]");
            arcs.add("[" + edge.get(1).asInt() + ", " + edge.get(0).asInt() + "]");
        }
        TracedGraph graph = t.graph("model", Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes)
                + "], \"edges\": [" + String.join(", ", arcs) + "]}"));
        BeliefPropagation model = new BeliefPropagation(input.get("evidence"), input.get("edges"), graph);
        TracedGrid marginals = t.table("marginals", names, List.of("evidence", "belief", "exact"));
        for (int i = 0; i < model.count; i++) {
            marginals.setText(i, 0, cellText(normalised(model.evidence[i])[1]));
        }
        double[] truth = model.exact();
        String summary;
        if (model.isTree()) {
            t.note("The graph is a tree. First sweep: every variable sends towards " + names.get(0) + ", leaves first");
            model.collect(0, -1);
            t.note("Second sweep: " + names.get(0) + " sends back out, and each variable passes it on");
            model.distribute(0, -1);
            model.showBeliefs();
            summary = "Two sweeps, one message each way on every edge";
        } else {
            t.note("The graph has a loop, so no order of sending finishes the job. Every edge starts with "
                    + "0.50 each way and all messages are updated together, round after round");
            int maxRounds = input.get("max_rounds").asInt();
            int watch = input.get("watch").asInt();
            int rounds = loopy(model, maxRounds, input.get("tolerance").asDouble(), watch, truth[watch], t);
            summary = rounds != -1
                    ? "The messages settled after " + rounds + " rounds"
                    : "The messages were still moving after " + maxRounds + " rounds";
        }
        double worst = 0.0;
        for (int i = 0; i < model.count; i++) {
            double belief = model.belief(i)[1];
            marginals.setText(i, 1, cellText(belief));
            marginals.setText(i, 2, cellText(truth[i]));
            double gap = belief > truth[i] ? belief - truth[i] : truth[i] - belief;
            marginals.mark(i, 1, gap < 0.0005 ? "done" : "target");
            if (gap > worst) {
                worst = gap;
            }
        }
        int assignments = 1 << model.count;
        if (worst < 0.0005) {
            t.note(summary + ". Every belief equals the marginal found by adding up all " + assignments + " assignments");
        } else if (worst < 0.01) {
            t.note(summary + ". Every belief is within 0.01 of the marginal found by adding up all " + assignments
                    + " assignments: close, but not exact");
        } else {
            t.note(summary + ". The beliefs are off by up to " + twoPlaces(worst) + " from the marginals found by "
                    + "adding up all " + assignments + " assignments");
        }
    }
}
