// Activation patching: find which parts of a network carry a behaviour by transplanting activations between two runs.
//
// The network is run on a clean input and on a corrupted input that changes its answer. Then, for one
// component at a time, the corrupted run is repeated with that component's activation overwritten by its
// value from the clean run. How far the output moves back towards the clean output is that component's
// share of the behaviour, on this pair of inputs. The network is small and fixed: its weights are the input.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class ActivationPatching {
    private ActivationPatching() {}

    /**
     * A feed-forward network given as a graph: an edge u -> v with weight w feeds w times u's activation into v.
     *
     * <p>Nodes are listed so that every edge runs forward. A node with no incoming edge is an input. Every other
     * node adds up what its edges bring and applies ReLU, except the last node, the output, which only adds.
     */
    static final class Network {
        final int size;
        final List<List<TracedGraph.Edge>> incoming = new ArrayList<>();
        final List<Integer> inputs = new ArrayList<>();
        final int output;

        Network(TracedGraph graph) {
            size = graph.size();
            for (int v = 0; v < size; v++) {
                incoming.add(new ArrayList<>());
            }
            for (TracedGraph.Edge edge : graph.edges()) {
                incoming.get(edge.v()).add(edge);
            }
            for (int v = 0; v < size; v++) {
                if (incoming.get(v).isEmpty()) {
                    inputs.add(v);
                }
            }
            output = size - 1;
        }

        /** The units that can be patched: everything between the inputs and the output. */
        List<Integer> components() {
            List<Integer> units = new ArrayList<>();
            for (int v = 0; v < size; v++) {
                if (!incoming.get(v).isEmpty() && v != output) {
                    units.add(v);
                }
            }
            return units;
        }

        /** Every node's activation for the given input values. A patched node takes the given value instead. */
        double[] run(double[] values, Map<Integer, Double> patch) {
            double[] activation = new double[size];
            for (int k = 0; k < inputs.size(); k++) {
                activation[inputs.get(k)] = values[k];
            }
            for (int v = 0; v < size; v++) {
                if (patch.containsKey(v)) {
                    activation[v] = patch.get(v);
                } else if (!incoming.get(v).isEmpty()) {
                    double total = 0.0;
                    for (TracedGraph.Edge edge : incoming.get(v)) {
                        total += edge.weight() * activation[edge.u()];
                    }
                    activation[v] = v == output || total > 0.0 ? total : 0.0;
                }
            }
            return activation;
        }
    }

    /** Show a run node by node: each node's incoming edges light up, then its activation appears. */
    private static void showForward(Network network, TracedGraph graph, Double[] shown, double[] activation) {
        for (int v = 0; v < network.size; v++) {
            for (TracedGraph.Edge edge : network.incoming.get(v)) {
                graph.inspect(edge.u(), v);
            }
            graph.setValue(v, activation[v]);
            shown[v] = activation[v];
        }
    }

    /** Put a run's activations beside the nodes, touching only those that differ from what is on screen. */
    private static void display(TracedGraph graph, Double[] shown, double[] activation) {
        for (int v = 0; v < activation.length; v++) {
            if (shown[v] == null || shown[v] != activation[v]) {
                graph.setValue(v, activation[v]);
                shown[v] = activation[v];
            }
        }
    }

    /** A share as a whole percentage, rounded half away from zero. */
    static int percent(double share) {
        double scaled = share * 100.0;
        return scaled >= 0.0 ? (int) (scaled + 0.5) : -(int) (-scaled + 0.5);
    }

    /** Re-run the corrupted input with these units held at their clean values; record the share restored. */
    private static int patchAndMeasure(Network network, TracedGraph graph, TracedGrid table, int row,
            List<Integer> units, double[] clean, double[] corrupted, double[] corruptedInput, Double[] shown) {
        Map<Integer, Double> patch = new HashMap<>();
        for (int v : units) {
            graph.markNode(v, "pivot");
            patch.put(v, clean[v]);
        }
        double[] patched = network.run(corruptedInput, patch);
        display(graph, shown, patched);
        int out = network.output;
        table.setReal(row, 2, patched[out]);
        int restored = percent((patched[out] - corrupted[out]) / (clean[out] - corrupted[out]));
        table.set(row, 3, restored);
        for (int v : units) {
            graph.markNode(v, "idle");
        }
        display(graph, shown, corrupted);
        return restored;
    }

    private static double[] numbers(Json list) {
        List<Json> items = list.asList();
        double[] values = new double[items.size()];
        for (int k = 0; k < values.length; k++) {
            values[k] = items.get(k).asDouble();
        }
        return values;
    }

    public static void run(Json input, Tracer t) {
        TracedGraph graph = t.graph("network", input.get("network"));
        Network network = new Network(graph);
        t.legend("pivot", "Patched");
        List<Integer> components = network.components();
        List<List<Integer>> groups = new ArrayList<>();
        for (Json group : input.get("together").asList()) {
            List<Integer> units = new ArrayList<>();
            for (Json unit : group.asList()) {
                units.add(unit.asInt());
            }
            groups.add(units);
        }
        List<String> rows = new ArrayList<>();
        for (int v : components) {
            rows.add(graph.label(v));
        }
        for (List<Integer> group : groups) {
            List<String> labels = new ArrayList<>();
            for (int v : group) {
                labels.add(graph.label(v));
            }
            rows.add(String.join("+", labels));
        }
        TracedGrid table = t.table("patching", rows, List.of("clean", "corrupted", "output", "restored %"));
        Double[] shown = new Double[network.size];
        int out = network.output;

        double[] clean = network.run(numbers(input.get("clean")), Map.of());
        showForward(network, graph, shown, clean);
        for (int k = 0; k < components.size(); k++) {
            table.setReal(k, 0, clean[components.get(k)]);
        }
        t.set("clean output", clean[out]);

        t.note("The corrupted input: only the activations that change are rewritten");
        double[] corruptedInput = numbers(input.get("corrupted"));
        double[] corrupted = network.run(corruptedInput, Map.of());
        display(graph, shown, corrupted);
        for (int k = 0; k < components.size(); k++) {
            table.setReal(k, 1, corrupted[components.get(k)]);
        }
        t.set("corrupted output", corrupted[out]);
        if (clean[out] == corrupted[out]) {
            t.note("Both inputs give the same output: there is no difference for a patch to restore");
            return;
        }

        List<Integer> single = new ArrayList<>();
        for (int k = 0; k < components.size(); k++) {
            single.add(patchAndMeasure(network, graph, table, k, List.of(components.get(k)), clean, corrupted,
                    corruptedInput, shown));
        }
        int best = 0;
        for (int k = 0; k < components.size(); k++) {
            if (single.get(k) > single.get(best)) {
                best = k;
            }
        }
        if (!components.isEmpty()) {
            t.note("Patching " + rows.get(best) + " alone restores " + single.get(best) + "% of the clean output");
        }
        for (int k = 0; k < groups.size(); k++) {
            int row = components.size() + k;
            int together = patchAndMeasure(network, graph, table, row, groups.get(k), clean, corrupted, corruptedInput,
                    shown);
            int apart = 0;
            for (int v : groups.get(k)) {
                apart += single.get(components.indexOf(v));
            }
            t.note("Patched together, " + rows.get(row) + " restore " + together + "%; their single patches add up to "
                    + apart + "%");
        }
    }
}
