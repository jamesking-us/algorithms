// Magnitude pruning and the lottery ticket: remove the smallest weights of a trained network, in rounds.
//
// A small network is trained on points of the plane. Each round removes the weights smallest in size until a
// given share of all the weights is gone, measures the network as it is, then retrains what is left. The lottery
// ticket check then takes the surviving connections (the mask) back to the start: once with the values they had
// before any training ("rewound"), once with fresh random values, and trains each from there.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedNet;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class MagnitudePruning {
    private MagnitudePruning() {}

    /** Weights per hidden neuron: from x, from y, and to the output. */
    static final int PARTS = 3;

    /** The task: which points of the square from -1 to 1 are class 1. */
    static int label(String rule, double x, double y) {
        if (rule.equals("band")) {
            return -0.4 < x && x < 0.4 ? 1 : 0;
        }
        if (rule.equals("circle")) {
            return x * x + y * y < 0.45 ? 1 : 0;
        }
        return x > -0.2 && y > -0.2 ? 1 : 0; // "corner"
    }

    /** `count` points drawn evenly over the square, each with its class: [x, y, class]. */
    static List<double[]> makePoints(Prng prng, int count, String rule) {
        List<double[]> points = new ArrayList<>();
        for (int n = 0; n < count; n++) {
            double x = prng.nextDouble() * 2.0 - 1.0;
            double y = prng.nextDouble() * 2.0 - 1.0;
            points.add(new double[] {x, y, label(rule, x, y)});
        }
        return points;
    }

    /**
     * Two inputs, one hidden layer of tanh neurons, one sigmoid output. Weight k belongs to hidden neuron k / 3: part 0
     * comes from x, part 1 from y, part 2 goes to the output. Biases are never pruned.
     */
    static final class Network {
        final double[][] hiddenWeights;
        final double[] hiddenBiases;
        final double[] outputWeights;
        double outputBias;

        Network(double[][] hiddenWeights, double[] hiddenBiases, double[] outputWeights, double outputBias) {
            this.hiddenWeights = new double[hiddenWeights.length][];
            for (int j = 0; j < hiddenWeights.length; j++) {
                this.hiddenWeights[j] = new double[] {hiddenWeights[j][0], hiddenWeights[j][1]};
            }
            this.hiddenBiases = hiddenBiases.clone();
            this.outputWeights = outputWeights.clone();
            this.outputBias = outputBias;
        }

        Network copy() {
            return new Network(hiddenWeights, hiddenBiases, outputWeights, outputBias);
        }

        int size() {
            return PARTS * hiddenBiases.length;
        }

        double weight(int k) {
            int j = k / PARTS;
            return k % PARTS == 2 ? outputWeights[j] : hiddenWeights[j][k % PARTS];
        }

        void setWeight(int k, double value) {
            int j = k / PARTS;
            if (k % PARTS == 2) {
                outputWeights[j] = value;
            } else {
                hiddenWeights[j][k % PARTS] = value;
            }
        }

        double[] hiddenOutputs(double x, double y) {
            double[] outputs = new double[hiddenBiases.length];
            for (int j = 0; j < hiddenBiases.length; j++) {
                outputs[j] = Fmath.tanh(hiddenBiases[j] + hiddenWeights[j][0] * x + hiddenWeights[j][1] * y);
            }
            return outputs;
        }

        /** The probability the network gives to class 1. */
        double predict(double x, double y) {
            double[] hidden = hiddenOutputs(x, y);
            double total = outputBias;
            for (int j = 0; j < hidden.length; j++) {
                total += outputWeights[j] * hidden[j];
            }
            return Fmath.sigmoid(total);
        }
    }

    /** Weights drawn evenly from -1 to 1, biases at zero. */
    static Network randomNetwork(int hidden, Prng prng) {
        double[][] hiddenWeights = new double[hidden][];
        for (int j = 0; j < hidden; j++) {
            double fromX = prng.nextDouble() * 2.0 - 1.0;
            double fromY = prng.nextDouble() * 2.0 - 1.0;
            hiddenWeights[j] = new double[] {fromX, fromY};
        }
        double[] outputWeights = new double[hidden];
        for (int j = 0; j < hidden; j++) {
            outputWeights[j] = prng.nextDouble() * 2.0 - 1.0;
        }
        return new Network(hiddenWeights, new double[hidden], outputWeights, 0.0);
    }

    /** Full-batch gradient descent on the mean cross-entropy. A removed weight stays at zero: it is never updated. */
    static void train(Network network, boolean[] alive, List<double[]> points, int epochs, double rate) {
        int hidden = network.hiddenBiases.length;
        for (int epoch = 0; epoch < epochs; epoch++) {
            double[] slopes = new double[network.size()];
            double[] biasSlopes = new double[hidden];
            double outputBiasSlope = 0.0;
            for (double[] point : points) {
                double x = point[0];
                double y = point[1];
                double[] values = network.hiddenOutputs(x, y);
                double total = network.outputBias;
                for (int j = 0; j < hidden; j++) {
                    total += network.outputWeights[j] * values[j];
                }
                double error = Fmath.sigmoid(total) - point[2];
                outputBiasSlope += error;
                for (int j = 0; j < hidden; j++) {
                    slopes[PARTS * j + 2] += error * values[j];
                    double back = error * network.outputWeights[j] * (1.0 - values[j] * values[j]);
                    slopes[PARTS * j] += back * x;
                    slopes[PARTS * j + 1] += back * y;
                    biasSlopes[j] += back;
                }
            }
            int count = points.size();
            for (int k = 0; k < network.size(); k++) {
                if (alive[k]) {
                    network.setWeight(k, network.weight(k) - rate * slopes[k] / count);
                }
            }
            for (int j = 0; j < hidden; j++) {
                network.hiddenBiases[j] -= rate * biasSlopes[j] / count;
            }
            network.outputBias -= rate * outputBiasSlope / count;
        }
    }

    /** The percentage of points the network puts in the right class. */
    static int accuracy(Network network, List<double[]> points) {
        int right = 0;
        for (double[] point : points) {
            if ((network.predict(point[0], point[1]) >= 0.5) == (point[2] == 1.0)) {
                right++;
            }
        }
        return 100 * right / points.size();
    }

    /** Remove the smallest surviving weights (by size; the lower number first on a tie) until `keep` are left. */
    static int prune(Network network, boolean[] alive, int keep) {
        List<Integer> survivors = new ArrayList<>();
        for (int k = 0; k < network.size(); k++) {
            if (alive[k]) {
                survivors.add(k);
            }
        }
        survivors.sort((a, b) -> {
            int bySize = Double.compare(Math.abs(network.weight(a)), Math.abs(network.weight(b)));
            return bySize != 0 ? bySize : Integer.compare(a, b);
        });
        int removed = 0;
        for (int n = 0; n < survivors.size() - keep; n++) {
            alive[survivors.get(n)] = false;
            network.setWeight(survivors.get(n), 0.0);
            removed++;
        }
        return removed;
    }

    /** A copy of the network with the removed weights set to zero. */
    static Network masked(Network network, boolean[] alive) {
        Network copy = network.copy();
        for (int k = 0; k < copy.size(); k++) {
            if (!alive[k]) {
                copy.setWeight(k, 0.0);
            }
        }
        return copy;
    }

    private static void showWeights(Network network, TracedNet view) {
        view.setWeights(1, network.hiddenWeights, network.hiddenBiases);
        view.setWeights(2, new double[][] {network.outputWeights}, new double[] {network.outputBias});
    }

    /** Draw the weights (a removed one is a faint zero) and the network's output over the plane. */
    static void show(Network network, TracedNet view, TracedPlane plane) {
        showWeights(network, view);
        plane.setField(21, 21, network::predict, false, 0.0, 1.0);
    }

    public static void run(Json input, Tracer t) {
        Prng prng = new Prng(input.get("seed").asLong());
        String rule = input.get("rule").asString();
        List<double[]> training = makePoints(prng, input.get("train").asInt(), rule);
        List<double[]> test = makePoints(prng, input.get("test").asInt(), rule);
        int hidden = input.get("hidden").asInt();
        int epochs = input.get("epochs").asInt();
        double rate = input.get("rate").asDouble();
        Network network = randomNetwork(hidden, prng);
        Network start = network.copy(); // the values every weight had before training, kept for rewinding
        boolean[] alive = new boolean[network.size()];
        Arrays.fill(alive, true);
        int total = network.size();

        t.legend("done", "Rewound beats a fresh start");
        t.legend("rejected", "No better than the commoner class");
        TracedNet view = t.net("network", new int[] {2, hidden, 1}, List.of("x", "y"), List.of("class 1"));
        TracedPlane plane = t.plane("output", input.get("plane"));
        for (double[] point : training) {
            int dot = plane.add(point[0], point[1]);
            plane.group(dot, (int) point[2]);
        }
        int[] rounds = input.get("rounds").asIntArray();
        List<String> rows = new ArrayList<>();
        rows.add("dense");
        for (int share : rounds) {
            rows.add(share + "% removed");
        }
        TracedGrid table = t.table("rounds", rows, List.of("weights", "pruned", "retrained", "rewound", "fresh start"));
        TracedPlot chart = t.plot("test accuracy", List.of("pruned", "retrained", "rewound", "fresh start"),
                "% of weights removed", "test accuracy %", new PlotOptions().yRange(0, 100));
        int ones = 0;
        for (double[] point : test) {
            if (point[2] == 1.0) {
                ones++;
            }
        }
        int majority = 100 * Math.max(ones, test.size() - ones) / test.size();
        chart.reference("always the commoner class", majority);

        train(network, alive, training, epochs, rate);
        int dense = accuracy(network, test);
        show(network, view, plane);
        table.set(0, 0, total);
        table.set(0, 1, dense);
        chart.reference("dense", dense);
        t.note("The dense network after " + epochs + " epochs: " + total + " weights, " + dense + "% right on "
                + test.size() + " test points");

        int bestGap = 0;
        int bestRound = 0;
        int keep = total;
        for (int r = 0; r < rounds.length; r++) {
            int row = r + 1;
            int share = rounds[r];
            keep = total - (total * share + 50) / 100;
            int removed = prune(network, alive, keep);
            t.set("weights left", keep);
            show(network, view, plane);
            int pruned = accuracy(network, test);
            table.set(row, 0, keep);
            table.set(row, 1, pruned);
            chart.add("pruned", share, pruned);
            t.note("Remove the " + removed + " smallest weights: " + keep + " of " + total
                    + " are left, and without retraining " + pruned + "% are right");

            train(network, alive, training, input.get("retrain").asInt(), rate);
            show(network, view, plane);
            int retrained = accuracy(network, test);
            table.set(row, 2, retrained);
            chart.add("retrained", share, retrained);

            // The lottery ticket check: the same mask, trained from the start.
            Network ticket = masked(start, alive);
            showWeights(ticket, view);
            train(ticket, alive, training, epochs, rate);
            show(ticket, view, plane);
            int rewound = accuracy(ticket, test);
            table.set(row, 3, rewound);
            chart.add("rewound", share, rewound);

            Network fresh = masked(randomNetwork(hidden, prng), alive);
            showWeights(fresh, view);
            train(fresh, alive, training, epochs, rate);
            show(fresh, view, plane);
            int restarted = accuracy(fresh, test);
            table.set(row, 4, restarted);
            chart.add("fresh start", share, restarted);
            if (rewound - restarted > bestGap) {
                bestGap = rewound - restarted;
                bestRound = row;
            }
            t.note("Retrained, the pruned network gets " + retrained + "%. The same " + keep
                    + " connections trained from the start: " + rewound + "% with their original starting values, "
                    + restarted + "% with fresh ones");
            show(network, view, plane);
        }

        if (bestGap >= 5) {
            table.mark(bestRound, 3, "done");
            t.note("At " + rows.get(bestRound) + " the rewound ticket beats a fresh start by " + bestGap
                    + " points: here the starting values matter, not only which connections survive");
        } else {
            t.note("Fresh starting values do as well as the rewound ones here: on this task the mask alone carries what was learnt");
        }
        int last = rounds.length;
        if (table.value(last, 2) <= majority + 2) {
            table.mark(last, 2, "rejected");
            t.note("With " + keep + " weights left even retraining does no better than always answering the commoner class ("
                    + majority + "%): too much was removed");
        }
    }
}
