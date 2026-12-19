// Linear probe: train a logistic regression on a layer's activations to see what can be read from them with a straight cut.
//
// The network is small and fixed: its weights are the input. Random points are run through it, the activations
// of each hidden layer are kept, and a probe (one weight per unit and a bias) is trained at each layer to
// predict a property of the point. Accuracy is measured on points the probe never saw. The same probe is then
// trained on shuffled labels: whatever it scores there, it scores by memorising.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedNet;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LinearProbe {
    private LinearProbe() {}

    /** Held-out accuracy, in percent, from which a property counts as read by the probe. */
    static final int READABLE = 90;

    /**
     * Fully connected layers: each hidden layer is a ReLU of weights · (the layer before) + biases, and the
     * output layer is the same sum without the ReLU.
     */
    static final class Network {
        final double[][][] weights;
        final double[][] biases;

        Network(Json layers) {
            weights = new double[layers.size()][][];
            biases = new double[layers.size()][];
            for (int k = 0; k < layers.size(); k++) {
                Json rows = layers.get(k).get("weights");
                weights[k] = new double[rows.size()][];
                for (int j = 0; j < rows.size(); j++) {
                    weights[k][j] = numbers(rows.get(j));
                }
                biases[k] = numbers(layers.get(k).get("biases"));
            }
        }

        private static double[] numbers(Json list) {
            double[] values = new double[list.size()];
            for (int i = 0; i < values.length; i++) {
                values[i] = list.get(i).asDouble();
            }
            return values;
        }

        /** The values of every layer for one input point: the hidden layers in order, then the output. */
        double[][] activations(double[] point) {
            double[][] result = new double[weights.length][];
            double[] values = point;
            int last = weights.length - 1;
            for (int k = 0; k < weights.length; k++) {
                double[] layer = new double[weights[k].length];
                for (int j = 0; j < layer.length; j++) {
                    double total = biases[k][j];
                    for (int i = 0; i < values.length; i++) {
                        total += weights[k][j][i] * values[i];
                    }
                    layer[j] = k == last || total > 0.0 ? total : 0.0;
                }
                result[k] = layer;
                values = layer;
            }
            return result;
        }
    }

    /** The property the probe is asked to predict. Each is a fact about the input point alone. */
    static boolean hasProperty(String kind, double[] point) {
        double x = point[0];
        double y = point[1];
        switch (kind) {
            case "same sign":
                return x * y > 0.0;
            case "right half":
                return x > 0.0;
            case "checkerboard":
                // Squares half a unit wide, alternately in and out.
                int column = (int) ((x + 1.0) * 2.0);
                int row = (int) ((y + 1.0) * 2.0);
                return (column + row) % 2 == 0;
            default:
                return x + y > 0.0; // "upper right"
        }
    }

    /** log(sigmoid(x)), arranged so that neither tail overflows. */
    static double logSigmoid(double x) {
        if (x >= 0.0) {
            return -Fmath.log(1.0 + Fmath.exp(-x));
        }
        return x - Fmath.log(1.0 + Fmath.exp(x));
    }

    /** Logistic regression: a weight for each unit of the layer, and a bias. */
    static final class Probe {
        final double[] weights;
        double bias = 0.0;

        Probe(int width) {
            weights = new double[width];
        }

        double score(double[] activation) {
            double total = bias;
            for (int i = 0; i < weights.length; i++) {
                total += weights[i] * activation[i];
            }
            return total;
        }

        boolean predicts(double[] activation) {
            return score(activation) > 0.0;
        }

        /** The mean of -log(probability given to the true label). */
        double loss(double[][] activations, List<Boolean> labels) {
            double total = 0.0;
            for (int k = 0; k < labels.size(); k++) {
                double score = score(activations[k]);
                total -= labels.get(k) ? logSigmoid(score) : logSigmoid(-score);
            }
            return total / labels.size();
        }

        /** One step of gradient descent on the loss over all the training points. */
        void step(double[][] activations, List<Boolean> labels, double rate) {
            double[] slope = new double[weights.length];
            double biasSlope = 0.0;
            for (int k = 0; k < labels.size(); k++) {
                double error = Fmath.sigmoid(score(activations[k])) - (labels.get(k) ? 1.0 : 0.0);
                for (int i = 0; i < slope.length; i++) {
                    slope[i] += error * activations[k][i];
                }
                biasSlope += error;
            }
            int count = labels.size();
            for (int i = 0; i < slope.length; i++) {
                weights[i] -= rate * slope[i] / count;
            }
            bias -= rate * biasSlope / count;
        }

        double accuracy(double[][] activations, List<Boolean> labels) {
            int right = 0;
            for (int k = 0; k < labels.size(); k++) {
                if (predicts(activations[k]) == labels.get(k)) {
                    right++;
                }
            }
            return (double) right / labels.size();
        }
    }

    /** Fit the probe, adding its loss to the chart every `every` epochs. */
    private static void train(Probe probe, double[][] activations, List<Boolean> labels, double rate, int epochs,
            int every, TracedPlot chart, String name) {
        chart.add(name, 0, probe.loss(activations, labels));
        for (int epoch = 1; epoch <= epochs; epoch++) {
            probe.step(activations, labels, rate);
            if (epoch % every == 0 || epoch == epochs) {
                chart.add(name, epoch, probe.loss(activations, labels));
            }
        }
    }

    /** A share as a whole percentage, rounded half away from zero. */
    static int percent(double share) {
        double scaled = share * 100.0;
        return scaled >= 0.0 ? (int) (scaled + 0.5) : -(int) (-scaled + 0.5);
    }

    /** Newton's method for the square root: the same steps in every language. */
    static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double guess = x > 1.0 ? x : 1.0;
        for (int k = 0; k < 80; k++) {
            double better = 0.5 * (guess + x / guess);
            if (better >= guess) {
                break;
            }
            guess = better;
        }
        return guess;
    }

    /** The cosine of the angle between two directions; 0 if either has no length. */
    static double cosine(double[] a, double[] b) {
        double dot = 0.0;
        double aSquare = 0.0;
        double bSquare = 0.0;
        for (int i = 0; i < a.length; i++) {
            dot += a[i] * b[i];
            aSquare += a[i] * a[i];
            bSquare += b[i] * b[i];
        }
        double length = squareRoot(aSquare) * squareRoot(bSquare);
        return length > 0.0 ? dot / length : 0.0;
    }

    /** Points spread evenly over the square from -1 to 1. */
    static double[][] makePoints(Prng prng, int count) {
        double[][] points = new double[count][];
        for (int n = 0; n < count; n++) {
            double x = 2.0 * prng.nextDouble() - 1.0;
            double y = 2.0 * prng.nextDouble() - 1.0;
            points[n] = new double[] {x, y};
        }
        return points;
    }

    private static List<Boolean> labelsOf(String kind, double[][] points) {
        List<Boolean> labels = new ArrayList<>();
        for (double[] point : points) {
            labels.add(hasProperty(kind, point));
        }
        return labels;
    }

    /** The same labels dealt out to the points at random: the control task. */
    private static List<Boolean> shuffled(List<Boolean> labels, Prng prng) {
        List<Boolean> copy = new ArrayList<>(labels);
        prng.shuffle(copy);
        return copy;
    }

    /** Mark the held-out points this probe gets wrong, and clear the marks of the probe before. */
    private static void showMistakes(Probe probe, double[][] activations, List<Boolean> labels, TracedPlane plane,
            List<Integer> dots) {
        List<Integer> wrong = new ArrayList<>();
        for (int k = 0; k < dots.size(); k++) {
            if (probe.predicts(activations[k]) != labels.get(k)) {
                wrong.add(dots.get(k));
            }
        }
        plane.markAll(dots, "idle");
        if (!wrong.isEmpty()) {
            plane.markAll(wrong, "target");
        }
    }

    /** One layer's activations for every point. */
    private static double[][] layerOf(double[][][] activations, int layer) {
        double[][] values = new double[activations.length][];
        for (int k = 0; k < activations.length; k++) {
            values[k] = activations[k][layer];
        }
        return values;
    }

    public static void run(Json input, Tracer t) {
        Network network = new Network(input.get("layers"));
        String kind = input.get("property").asString();
        Prng prng = new Prng(input.get("seed").asLong());
        double[][] trainPoints = makePoints(prng, input.get("train").asInt());
        double[][] testPoints = makePoints(prng, input.get("held_out").asInt());
        List<Boolean> trainLabels = labelsOf(kind, trainPoints);
        List<Boolean> testLabels = labelsOf(kind, testPoints);
        List<Boolean> controlTrain = shuffled(trainLabels, prng);
        List<Boolean> controlTest = shuffled(testLabels, prng);
        double[][][] trainActivations = new double[trainPoints.length][][];
        for (int k = 0; k < trainPoints.length; k++) {
            trainActivations[k] = network.activations(trainPoints[k]);
        }
        double[][][] testActivations = new double[testPoints.length][][];
        for (int k = 0; k < testPoints.length; k++) {
            testActivations[k] = network.activations(testPoints[k]);
        }
        t.legend("target", "Probe wrong");
        t.legend("done", "Read by the probe");

        int depth = network.weights.length;
        int[] sizes = new int[depth + 1];
        sizes[0] = 2;
        for (int k = 0; k < depth; k++) {
            sizes[k + 1] = network.biases[k].length;
        }
        List<String> outputs = new ArrayList<>();
        for (Json name : input.get("outputs").asList()) {
            outputs.add(name.asString());
        }
        TracedNet net = t.net("network", sizes, List.of("x", "y"), outputs);
        for (int k = 0; k < depth; k++) {
            net.setWeights(k + 1, network.weights[k], network.biases[k]);
        }
        net.activate(0, testPoints[0]);
        for (int k = 0; k < depth; k++) {
            net.activate(k + 1, testActivations[0][k]);
        }
        TracedPlane plane = t.plane("held-out points", input.get("plane"));
        List<Integer> dots = new ArrayList<>();
        for (int k = 0; k < testPoints.length; k++) {
            dots.add(plane.add(testPoints[k][0], testPoints[k][1], null, testLabels.get(k) ? "diamond" : "dot"));
        }
        t.set("property", kind);
        t.note("Diamonds have the property '" + kind + "', dots do not; the probes never train on these points");

        int[] probed = input.get("probed").asIntArray();
        List<String> names = new ArrayList<>();
        for (int layer : probed) {
            names.add("layer " + layer);
        }
        List<String> series = new ArrayList<>(names);
        for (String name : names) {
            series.add(name + " shuffled");
        }
        TracedPlot chart = t.plot("probe loss", series, "epoch", "loss on the training points");
        TracedGrid table = t.table("accuracy", names,
                List.of("train %", "held-out %", "shuffled train %", "shuffled held-out %"));
        double rate = input.get("rate").asDouble();
        int epochs = input.get("epochs").asInt();
        int every = input.get("every").asInt();
        int[] heldOut = new int[probed.length];
        int[] memorised = new int[probed.length];
        int overlap = 0;
        boolean compared = false; // whether the last probe could be compared with the output weights
        for (int row = 0; row < probed.length; row++) {
            int layer = probed[row] - 1;
            double[][] inputs = layerOf(trainActivations, layer);
            double[][] tests = layerOf(testActivations, layer);

            Probe probe = new Probe(inputs[0].length);
            train(probe, inputs, trainLabels, rate, epochs, every, chart, names.get(row));
            table.set(row, 0, percent(probe.accuracy(inputs, trainLabels)));
            int accuracy = percent(probe.accuracy(tests, testLabels));
            table.set(row, 1, accuracy);
            showMistakes(probe, tests, testLabels, plane, dots);
            heldOut[row] = accuracy;
            if (accuracy >= READABLE) {
                table.mark(row, 1, "done");
            }

            // The control: the same activations, the same number of each label, but no rule joining them.
            Probe control = new Probe(inputs[0].length);
            train(control, inputs, controlTrain, rate, epochs, every, chart, names.get(row) + " shuffled");
            int fitted = percent(control.accuracy(inputs, controlTrain));
            table.set(row, 2, fitted);
            table.set(row, 3, percent(control.accuracy(tests, controlTest)));
            memorised[row] = fitted;

            if (probed[row] == depth - 1 && network.weights[depth - 1].length == 1 && accuracy >= READABLE) {
                // The output is a weighted sum of this layer: does it read along the direction the probe found?
                overlap = percent(cosine(probe.weights, network.weights[depth - 1][0]));
                compared = true;
            }
        }

        int best = 0;
        int worst = heldOut[0];
        for (int row = 0; row < probed.length; row++) {
            if (heldOut[row] > heldOut[best]) {
                best = row;
            }
            if (heldOut[row] < worst) {
                worst = heldOut[row];
            }
        }
        if (memorised[best] >= READABLE) {
            t.note("The same probe fits " + memorised[best]
                    + "% of shuffled labels on its training points: a high training accuracy proves nothing here");
        } else if (heldOut[best] < READABLE) {
            t.note("No probe here reads '" + kind + "' (" + heldOut[best]
                    + "% held out at best): a probe finds only what is laid out along a line");
        } else if (worst >= READABLE) {
            t.note("'" + kind + "' can be read with a straight cut at every layer probed");
        } else {
            t.note("'" + kind + "' can be read with a straight cut at " + names.get(best) + " (" + heldOut[best]
                    + "%); the other probes fall short");
        }
        if (compared) {
            t.set("probe along output weights %", overlap);
            if (-50 < overlap && overlap < 50) {
                t.note("The output's weights are almost at right angles to the probe's (" + overlap
                        + "%): readable here, but the output does not read along this direction");
            } else {
                t.note("The output's weights run along the probe's direction (" + overlap
                        + "%): the network computes its answer along it");
            }
        }
    }
}
