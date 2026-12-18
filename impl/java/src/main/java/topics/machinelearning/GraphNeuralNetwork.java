// Message passing in a graph network: every node repeatedly mixes its state with the mean of its neighbours'.
//
// One round is one layer. Each node collects the mean of its neighbours' states (the message), combines it
// with its own state through three weights shared by all nodes, and squashes the result with tanh. After k
// rounds a node's state depends on everything within k hops, and on nothing further away. A readout then
// labels each node by the sign of its state. The weights are given in the input: nothing is trained here.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class GraphNeuralNetwork {
    private GraphNeuralNetwork() {}

    /** The three numbers every node uses: for its own state, for the mean of its neighbours, and a bias. */
    record Layer(double own, double neighbours, double bias) {
        double update(double state, double message) {
            return Fmath.tanh(own * state + neighbours * message + bias);
        }
    }

    /** Each node's neighbours, in input order, for the rounds that are not shown edge by edge. */
    static List<List<Integer>> neighbourLists(TracedGraph graph) {
        List<List<Integer>> lists = new ArrayList<>();
        for (int v = 0; v < graph.size(); v++) {
            lists.add(new ArrayList<>());
        }
        for (TracedGraph.Edge edge : graph.edges()) {
            lists.get(edge.u()).add(edge.v());
            lists.get(edge.v()).add(edge.u());
        }
        return lists;
    }

    /** One round. Every node reads the states of the round before; none sees a neighbour's new state. */
    static double[] messageRound(TracedGraph graph, List<List<Integer>> adjacent, Layer layer, double[] states,
            boolean detailed) {
        double[] fresh = new double[graph.size()];
        for (int v = 0; v < graph.size(); v++) {
            double total = 0.0;
            if (detailed) {
                for (int u : graph.neighbors(v)) {
                    total += states[u];
                }
            } else {
                for (int u : adjacent.get(v)) {
                    total += states[u];
                }
            }
            int count = adjacent.get(v).size();
            double message = count > 0 ? total / count : 0.0;
            fresh[v] = layer.update(states[v], message);
        }
        return fresh;
    }

    /** The class a state stands for: 0 or 1 by its sign, or -1 when it is too close to zero to call. */
    static int readOut(double state, double margin) {
        if (state > margin) {
            return 0;
        }
        if (state < -margin) {
            return 1;
        }
        return -1;
    }

    /** Write every node's state beside it and colour the node by what the readout would say now. */
    private static void show(TracedGraph graph, double[] states, int[] shown, double margin) {
        for (int v = 0; v < graph.size(); v++) {
            graph.setValue(v, states[v]);
            int label = readOut(states[v], margin);
            if (label != shown[v]) {
                graph.markNode(v, label == 0 ? "done" : label == 1 ? "target" : "idle");
                shown[v] = label;
            }
        }
    }

    /** The smallest and the largest state. */
    private static double[] spread(double[] states) {
        double low = states[0];
        double high = states[0];
        for (double s : states) {
            if (s < low) {
                low = s;
            }
            if (s > high) {
                high = s;
            }
        }
        return new double[] {low, high};
    }

    public static void run(Json input, Tracer t) {
        TracedGraph graph = t.graph("graph", input.get("graph"));
        Json weights = input.get("weights");
        Layer layer = new Layer(weights.get("self").asDouble(), weights.get("neighbours").asDouble(),
                weights.get("bias").asDouble());
        double margin = input.get("margin").asDouble();
        List<Json> features = input.get("features").asList();
        double[] states = new double[features.size()];
        for (int v = 0; v < states.length; v++) {
            states[v] = features.get(v).asDouble();
        }
        List<Json> truth = input.get("truth").asList();
        List<List<Integer>> adjacent = neighbourLists(graph);
        t.legend("done", "Class A");
        t.legend("target", "Class B");
        TracedPlot chart = t.plot("states", List.of("largest", "smallest"), "round", "state");

        int[] shown = new int[graph.size()];
        Arrays.fill(shown, -1);
        t.set("round", 0);
        show(graph, states, shown, margin);
        double[] range = spread(states);
        chart.add("largest", 0, range[1]);
        chart.add("smallest", 0, range[0]);

        int rounds = input.get("rounds").asInt();
        int detail = input.get("detail").asInt();
        for (int r = 1; r <= rounds; r++) {
            t.set("round", r);
            states = messageRound(graph, adjacent, layer, states, r <= detail);
            if (r == detail && rounds > detail) {
                t.note("Later rounds repeat exactly these steps: from here on only the new states are shown");
            }
            show(graph, states, shown, margin);
            range = spread(states);
            chart.add("largest", r, range[1]);
            chart.add("smallest", r, range[0]);
            t.set("spread", range[1] - range[0]);
        }

        int correct = 0;
        int undecided = 0;
        for (int v = 0; v < graph.size(); v++) {
            int label = readOut(states[v], margin);
            if (label == -1) {
                undecided++;
            } else if (label == truth.get(v).asInt()) {
                correct++;
            }
        }
        t.set("correct", correct);
        t.set("undecided", undecided);
        int wrong = graph.size() - correct - undecided;
        if (undecided > 0) {
            t.note("After " + rounds + " rounds " + undecided
                    + " nodes are still undecided: nothing has reached them, or it has faded");
        } else if (wrong > 0) {
            t.note("After " + rounds + " rounds the states are nearly equal and " + wrong
                    + " nodes carry the other community's label");
        } else {
            t.note("After " + rounds + " rounds every node carries its own community's label");
        }
    }
}
