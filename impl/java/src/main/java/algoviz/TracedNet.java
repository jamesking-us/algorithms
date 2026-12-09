package algoviz;

import java.util.ArrayList;
import java.util.List;

/**
 * A picture of a layered, fully connected neural network. The network's numbers live in the
 * algorithm's own arrays; this shows them. Layer 0 is the inputs.
 */
public final class TracedNet {
    private final Tracer t;
    private final String id;

    TracedNet(Tracer t, String id, int[] layers, List<String> inputs, List<String> outputs) {
        this.t = t;
        this.id = id;
        t.emit("net.new", "id", id, "layers", layers.clone(),
                "inputs", inputs == null ? null : List.copyOf(inputs),
                "outputs", outputs == null ? null : List.copyOf(outputs));
    }

    /**
     * Show the weights and biases of the connections into a layer. weights[j][i] is the weight
     * from neuron i of the layer before to neuron j.
     */
    public void setWeights(int layer, double[][] weights, double[] biases) {
        List<double[]> rows = new ArrayList<>();
        for (double[] row : weights) {
            rows.add(row.clone());
        }
        t.emit("net.weights", "id", id, "layer", layer, "weights", rows, "biases", biases.clone());
    }

    /** Show the outputs of the neurons in a layer. */
    public void activate(int layer, double[] values) {
        t.emit("net.activate", "id", id, "layer", layer, "values", values.clone());
    }

    /** Show the error signal at the neurons in a layer. */
    public void error(int layer, double[] values) {
        t.emit("net.error", "id", id, "layer", layer, "values", values.clone());
    }

    /** Stop showing outputs and error signals, ready for the next example. */
    public void clear() {
        t.emit("net.clear", "id", id);
    }
}
