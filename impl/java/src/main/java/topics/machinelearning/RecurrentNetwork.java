// Recurrent network: one small layer of tanh neurons fed its own previous state, unrolled over a sequence and trained by backpropagation through time.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedNet;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class RecurrentNetwork {
    private RecurrentNetwork() {}

    /**
     * An Elman network: input x, a hidden state h of tanh neurons, and a linear output y.
     *
     * <p>h(t) = tanh(Wx·x(t) + Wh·h(t-1) + bh) and y(t) = v·h(t) + c, with h(0) = 0.
     * The same weights are used at every step: the hidden state is what carries the past.
     */
    public static final class Network {
        final double[] inputWeights;
        final double[][] recurrentWeights; // [j][i] connects neuron i at the step before to neuron j now
        final double[] hiddenBiases;
        final double[] outputWeights;
        double outputBias;

        public Network(int hidden, Prng prng) {
            // Small random weights between -1 and 1: equal weights would stay equal for ever.
            inputWeights = new double[hidden];
            recurrentWeights = new double[hidden][hidden];
            hiddenBiases = new double[hidden];
            for (int j = 0; j < hidden; j++) {
                inputWeights[j] = prng.nextDouble() * 2.0 - 1.0;
                for (int i = 0; i < hidden; i++) {
                    recurrentWeights[j][i] = prng.nextDouble() * 2.0 - 1.0;
                }
                hiddenBiases[j] = prng.nextDouble() * 2.0 - 1.0;
            }
            outputWeights = new double[hidden];
            for (int j = 0; j < hidden; j++) {
                outputWeights[j] = prng.nextDouble() * 2.0 - 1.0;
            }
            outputBias = prng.nextDouble() * 2.0 - 1.0;
        }

        int hidden() {
            return hiddenBiases.length;
        }

        /** The new hidden state from the input and the state one step before. */
        double[] step(double x, double[] before) {
            double[] state = new double[hidden()];
            for (int j = 0; j < hidden(); j++) {
                double total = hiddenBiases[j] + inputWeights[j] * x;
                for (int i = 0; i < before.length; i++) {
                    total += recurrentWeights[j][i] * before[i];
                }
                state[j] = Fmath.tanh(total);
            }
            return state;
        }

        double output(double[] state) {
            double total = outputBias;
            for (int j = 0; j < state.length; j++) {
                total += outputWeights[j] * state[j];
            }
            return total;
        }

        /** The weights into the hidden layer as the picture draws them: from x first, then from each earlier state. */
        double[][] cellWeights() {
            double[][] rows = new double[hidden()][];
            for (int j = 0; j < hidden(); j++) {
                rows[j] = prepend(inputWeights[j], recurrentWeights[j]);
            }
            return rows;
        }
    }

    private static double[] prepend(double first, double[] rest) {
        double[] all = new double[rest.length + 1];
        all[0] = first;
        System.arraycopy(rest, 0, all, 1, rest.length);
        return all;
    }

    /** Half the mean squared difference between output and target over the sequence. */
    static double loss(Network network, double[] xs, double[] targets) {
        double[] state = new double[network.hidden()];
        double total = 0.0;
        for (int t = 0; t < xs.length; t++) {
            state = network.step(xs[t], state);
            double difference = network.output(state) - targets[t];
            total += 0.5 * difference * difference;
        }
        return total / xs.length;
    }

    /** Runs the network over the sequence and back again, showing each step on the picture and the tables. */
    static final class Trainer {
        private final Network network;
        private final TracedNet view;
        private final TracedGrid sequence; // rows: input, target, output, error; one column per step
        private final TracedGrid states; // one row per hidden neuron; column 0 is the starting state
        private final List<double[]> history = new ArrayList<>();
        private final List<Double> outputs = new ArrayList<>();

        Trainer(Network network, TracedNet view, TracedGrid sequence, TracedGrid states) {
            this.network = network;
            this.view = view;
            this.sequence = sequence;
            this.states = states;
        }

        /** Unroll the network over the sequence. Keeps the hidden states, h(0) first, and the outputs. */
        void forward() {
            int hidden = network.hidden();
            history.clear();
            outputs.clear();
            history.add(new double[hidden]);
            for (int t = 0; t < sequence.cols(); t++) {
                double x = sequence.getReal(0, t);
                view.activate(0, prepend(x, history.get(t)));
                double[] state = network.step(x, history.get(t));
                view.activate(1, state);
                for (int j = 0; j < hidden; j++) {
                    states.setReal(j, t + 1, state[j]);
                }
                double y = network.output(state);
                view.activate(2, new double[] {y});
                sequence.setReal(2, t, y);
                history.add(state);
                outputs.add(y);
            }
        }

        /**
         * Backpropagation through time: walk the steps in reverse, passing blame from each state to the one before.
         *
         * <p>The blame stops at the start of every chunk of {@code chunk} steps (truncated backpropagation),
         * so no weight is ever changed to help an output more than {@code chunk} - 1 steps later.
         */
        void backward(double[] targets, double rate, int chunk) {
            int hidden = network.hidden();
            int steps = sequence.cols();
            double[] inputSlope = new double[hidden];
            double[][] recurrentSlope = new double[hidden][hidden];
            double[] biasSlope = new double[hidden];
            double[] outputSlope = new double[hidden];
            double outputBiasSlope = 0.0;
            double[] carried = new double[hidden]; // the blame passed back to h(t) from step t + 1
            for (int t = steps - 1; t >= 0; t--) {
                double error = outputs.get(t) - targets[t];
                sequence.setReal(3, t, error);
                view.error(2, new double[] {error});
                double[] state = history.get(t + 1);
                double[] before = history.get(t);
                // Blame on each neuron's weighted sum: from the output now, plus from the future, times the slope of tanh.
                double[] blame = new double[hidden];
                for (int j = 0; j < hidden; j++) {
                    blame[j] = (network.outputWeights[j] * error + carried[j]) * (1.0 - state[j] * state[j]);
                }
                view.error(1, blame);
                for (int j = 0; j < hidden; j++) {
                    outputSlope[j] += error * state[j];
                    inputSlope[j] += blame[j] * sequence.realValue(0, t);
                    for (int i = 0; i < hidden; i++) {
                        recurrentSlope[j][i] += blame[j] * before[i];
                    }
                    biasSlope[j] += blame[j];
                }
                outputBiasSlope += error;
                // Pass the blame back to the state one step earlier, unless this step starts a chunk.
                carried = new double[hidden];
                if (t % chunk != 0) {
                    for (int i = 0; i < hidden; i++) {
                        double total = 0.0;
                        for (int j = 0; j < hidden; j++) {
                            total += network.recurrentWeights[j][i] * blame[j];
                        }
                        carried[i] = total;
                    }
                }
                double xBlame = 0.0;
                for (int j = 0; j < hidden; j++) {
                    xBlame += network.inputWeights[j] * blame[j];
                }
                view.error(0, prepend(xBlame, carried));
            }

            // Update: every weight moves against the average of its slopes over the sequence.
            double scale = rate / steps;
            for (int j = 0; j < hidden; j++) {
                network.outputWeights[j] -= scale * outputSlope[j];
                network.inputWeights[j] -= scale * inputSlope[j];
                for (int i = 0; i < hidden; i++) {
                    network.recurrentWeights[j][i] -= scale * recurrentSlope[j][i];
                }
                network.hiddenBiases[j] -= scale * biasSlope[j];
            }
            network.outputBias -= scale * outputBiasSlope;
            view.setWeights(1, network.cellWeights(), network.hiddenBiases);
            view.setWeights(2, new double[][] {network.outputWeights}, new double[] {network.outputBias});
        }
    }

    public static void run(Json input, Tracer t) {
        // The sequence is a table: the inputs in row 0, the targets in row 1, and rows for the outputs and errors.
        TracedGrid sequence = t.grid("sequence", input.get("sequence"));
        double[] xs = new double[sequence.cols()];
        double[] targets = new double[sequence.cols()];
        for (int k = 0; k < sequence.cols(); k++) {
            xs[k] = sequence.realValue(0, k);
            targets[k] = sequence.realValue(1, k);
        }
        int hidden = input.get("hidden").asInt();
        int chunk = input.get("chunk").asInt();
        Network network = new Network(hidden, new Prng(input.get("seed").asLong()));

        List<String> neurons = new ArrayList<>();
        List<String> inputs = new ArrayList<>(List.of("x"));
        for (int j = 0; j < hidden; j++) {
            neurons.add("h" + (j + 1));
            inputs.add("h" + (j + 1) + " before");
        }
        List<String> steps = new ArrayList<>();
        for (int k = 0; k <= xs.length; k++) {
            steps.add(Integer.toString(k));
        }
        TracedGrid states = t.table("hidden state", neurons, steps);
        for (int j = 0; j < hidden; j++) {
            states.setReal(j, 0, 0.0);
        }
        TracedNet view = t.net("network", new int[] {1 + hidden, hidden, 1}, inputs, List.of("y"));
        view.setWeights(1, network.cellWeights(), network.hiddenBiases);
        view.setWeights(2, new double[][] {network.outputWeights}, new double[] {network.outputBias});
        TracedPlot chart = t.plot("loss", List.of("loss"), "epoch", "loss");
        t.set("chunk", chunk);
        Trainer trainer = new Trainer(network, view, sequence, states);

        int epochs = input.get("epochs").asInt();
        int every = input.get("every").asInt();
        double rate = input.get("rate").asDouble();
        chart.add("loss", 0, loss(network, xs, targets));
        for (int epoch = 1; epoch <= epochs; epoch++) {
            t.set("epoch", epoch);
            trainer.forward();
            trainer.backward(targets, rate, chunk);
            if (epoch == 1) {
                t.note("Later epochs repeat exactly these steps. From here on only the loss and the weights are shown");
                view.clear();
                t.pause(); // training goes on, but its steps are no longer recorded
            }
            if (epoch % every == 0 || epoch == epochs) {
                t.resume();
                t.set("epoch", epoch);
                view.setWeights(1, network.cellWeights(), network.hiddenBiases);
                view.setWeights(2, new double[][] {network.outputWeights}, new double[] {network.outputBias});
                chart.add("loss", epoch, loss(network, xs, targets));
                t.pause();
            }
        }
        t.resume();

        // Run the trained network over the sequence once more and compare its outputs with the targets.
        view.clear();
        trainer.forward();
        for (int k = 0; k < xs.length; k++) {
            double error = trainer.outputs.get(k) - targets[k];
            sequence.setReal(3, k, error);
            sequence.mark(2, k, Math.abs(error) < 0.25 ? "done" : "rejected");
        }
    }
}
