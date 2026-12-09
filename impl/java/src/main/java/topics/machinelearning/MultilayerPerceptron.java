// A multilayer perceptron trained by backpropagation: forward pass, error, backward pass, update.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedNet;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MultilayerPerceptron {
    private MultilayerPerceptron() {}

    public record Example(double x, double y, double target) {}

    /** Two inputs, one hidden layer of tanh neurons and a single sigmoid output. */
    public static final class Network {
        // hiddenWeights[j][i] connects input i to hidden neuron j.
        final double[][] hiddenWeights;
        final double[] hiddenBiases;
        final double[] outputWeights;
        double outputBias;

        public Network(int hidden, Prng prng) {
            // Start from random weights between -2 and 2: equal weights would stay equal for ever.
            hiddenWeights = new double[hidden][2];
            hiddenBiases = new double[hidden];
            outputWeights = new double[hidden];
            for (int j = 0; j < hidden; j++) {
                hiddenWeights[j][0] = prng.nextDouble() * 4.0 - 2.0;
                hiddenWeights[j][1] = prng.nextDouble() * 4.0 - 2.0;
                hiddenBiases[j] = prng.nextDouble() * 4.0 - 2.0;
            }
            for (int j = 0; j < hidden; j++) {
                outputWeights[j] = prng.nextDouble() * 4.0 - 2.0;
            }
            outputBias = prng.nextDouble() * 4.0 - 2.0;
        }

        /** What each hidden neuron outputs for one input: tanh of its weighted sum. */
        public double[] hiddenOutputs(double x, double y) {
            double[] outputs = new double[hiddenWeights.length];
            for (int j = 0; j < outputs.length; j++) {
                outputs[j] = Fmath.tanh(hiddenBiases[j] + hiddenWeights[j][0] * x + hiddenWeights[j][1] * y);
            }
            return outputs;
        }

        /** The network's answer, between 0 and 1: the sigmoid of the output neuron's weighted sum. */
        public double output(double[] hidden) {
            double total = outputBias;
            for (int j = 0; j < hidden.length; j++) {
                total += outputWeights[j] * hidden[j];
            }
            return Fmath.sigmoid(total);
        }

        public double predict(double x, double y) {
            return output(hiddenOutputs(x, y));
        }

        /** One step of gradient descent on one example. */
        public void train(double x, double y, double target, double rate, TracedNet view) {
            // Forward pass: compute the output, layer by layer.
            view.clear();
            view.activate(0, new double[] {x, y});
            double[] hidden = hiddenOutputs(x, y);
            view.activate(1, hidden);
            double output = output(hidden);
            view.activate(2, new double[] {output});

            // Backward pass. With a sigmoid output and cross-entropy loss, the output's error is just this.
            double outputError = output - target;
            view.error(2, new double[] {outputError});
            // Each hidden neuron is blamed in proportion to its weight, scaled by the slope of tanh.
            double[] hiddenErrors = new double[hidden.length];
            for (int j = 0; j < hidden.length; j++) {
                hiddenErrors[j] = outputError * outputWeights[j] * (1.0 - hidden[j] * hidden[j]);
            }
            view.error(1, hiddenErrors);

            // Update: move every weight against its share of the error.
            for (int j = 0; j < hidden.length; j++) {
                outputWeights[j] -= rate * outputError * hidden[j];
            }
            outputBias -= rate * outputError;
            view.setWeights(2, new double[][] {outputWeights}, new double[] {outputBias});
            for (int j = 0; j < hidden.length; j++) {
                hiddenWeights[j][0] -= rate * hiddenErrors[j] * x;
                hiddenWeights[j][1] -= rate * hiddenErrors[j] * y;
                hiddenBiases[j] -= rate * hiddenErrors[j];
            }
            view.setWeights(1, hiddenWeights, hiddenBiases);
        }
    }

    /** Mean cross-entropy: small when confident and right, large when confident and wrong. */
    public static double loss(Network network, List<Example> examples) {
        double total = 0.0;
        for (Example example : examples) {
            double output = network.predict(example.x(), example.y());
            output = Math.min(Math.max(output, 1e-12), 1.0 - 1e-12); // keep the logarithm finite when the network is certain
            if (example.target() == 1) {
                total -= Fmath.log(output);
            } else {
                total -= Fmath.log(1.0 - output);
            }
        }
        return total / examples.size();
    }

    /** Show where training has got to: the weights, the loss, and the output for every possible input. */
    private static void report(Network network, List<Example> examples, int epoch, Tracer t, TracedNet view,
            TracedPlane surface, TracedPlot chart) {
        t.set("epoch", epoch);
        view.setWeights(1, network.hiddenWeights, network.hiddenBiases);
        view.setWeights(2, new double[][] {network.outputWeights}, new double[] {network.outputBias});
        surface.setField(25, 25, network::predict, false);
        chart.add("loss", epoch, loss(network, examples));
    }

    /** Train for a number of epochs. Every step of the first is shown, then a report every few epochs. */
    public static void train(Network network, List<Example> examples, int epochs, double rate, int every,
            Tracer t, TracedNet view, TracedPlane surface, TracedPlot chart) {
        report(network, examples, 0, t, view, surface, chart);
        for (int epoch = 1; epoch <= epochs; epoch++) {
            for (Example example : examples) {
                network.train(example.x(), example.y(), example.target(), rate, view);
            }
            if (epoch == 1) {
                t.note("Later epochs repeat exactly these steps. From here on only the results are shown");
                view.clear();
                t.pause(); // training goes on, but its steps are no longer recorded
            }
            if (epoch % every == 0 || epoch == epochs) {
                t.resume();
                report(network, examples, epoch, t, view, surface, chart);
                t.pause();
            }
        }
        t.resume();
    }

    public static void run(Json input, Tracer t) {
        List<Example> examples = new ArrayList<>();
        for (Json example : input.get("examples").asList()) {
            examples.add(new Example(example.get(0).asDouble(), example.get(1).asDouble(), example.get(2).asDouble()));
        }
        int hidden = input.get("hidden").asInt();
        Network network = new Network(hidden, new Prng(input.get("seed").asLong()));
        TracedNet view = t.net("network", new int[] {2, hidden, 1}, List.of("x", "y"), List.of("class"));
        TracedPlane surface = t.plane("output", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        for (Example example : examples) {
            int point = surface.add(example.x(), example.y());
            surface.group(point, (int) example.target());
            points.add(point);
        }
        TracedPlot chart = t.plot("loss", List.of("loss"), "epoch", "loss");
        train(network, examples, input.get("epochs").asInt(), input.get("rate").asDouble(), input.get("every").asInt(),
                t, view, surface, chart);

        // Ask the trained network about each example in turn.
        for (int k = 0; k < examples.size(); k++) {
            Example example = examples.get(k);
            view.clear();
            view.activate(0, new double[] {example.x(), example.y()});
            double[] hiddenValues = network.hiddenOutputs(example.x(), example.y());
            view.activate(1, hiddenValues);
            double output = network.output(hiddenValues);
            view.activate(2, new double[] {output});
            surface.mark(points.get(k), (output >= 0.5) == (example.target() == 1) ? "done" : "rejected");
        }
    }
}
