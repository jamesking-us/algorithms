// Autoencoder: a network trained to copy its input to its output through a narrow middle layer, so it must invent a short code.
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

public final class Autoencoder {
    private Autoencoder() {}

    /** An encoder from n inputs to a code of 2 sigmoid neurons and a decoder from the code back to n sigmoid outputs. */
    static final class Network {
        final double[][] encoder; // [j][i] connects input i to code neuron j
        final double[] encoderBiases;
        final double[][] decoder; // [k][j] connects code neuron j to output k
        final double[] decoderBiases;

        Network(int size, int code, Prng prng) {
            // Small random weights between -1 and 1: equal weights would stay equal for ever.
            encoder = new double[code][size];
            encoderBiases = new double[code];
            for (int j = 0; j < code; j++) {
                for (int i = 0; i < size; i++) {
                    encoder[j][i] = prng.nextDouble() * 2.0 - 1.0;
                }
                encoderBiases[j] = prng.nextDouble() * 2.0 - 1.0;
            }
            decoder = new double[size][code];
            decoderBiases = new double[size];
            for (int k = 0; k < size; k++) {
                for (int j = 0; j < code; j++) {
                    decoder[k][j] = prng.nextDouble() * 2.0 - 1.0;
                }
                decoderBiases[k] = prng.nextDouble() * 2.0 - 1.0;
            }
        }

        /** The code: each middle neuron outputs the sigmoid of its weighted sum. */
        double[] encode(double[] pattern) {
            double[] code = new double[encoder.length];
            for (int j = 0; j < encoder.length; j++) {
                double total = encoderBiases[j];
                for (int i = 0; i < pattern.length; i++) {
                    total += encoder[j][i] * pattern[i];
                }
                code[j] = Fmath.sigmoid(total);
            }
            return code;
        }

        /** The reconstruction: each output neuron's guess, between 0 and 1, that its bit is on. */
        double[] decode(double[] code) {
            double[] output = new double[decoder.length];
            for (int k = 0; k < decoder.length; k++) {
                double total = decoderBiases[k];
                for (int j = 0; j < code.length; j++) {
                    total += decoder[k][j] * code[j];
                }
                output[k] = Fmath.sigmoid(total);
            }
            return output;
        }

        /** One step of gradient descent on one pattern: the pattern is both the input and the target. */
        void train(double[] pattern, double rate, TracedNet view) {
            view.clear();
            view.activate(0, pattern);
            double[] code = encode(pattern);
            view.activate(1, code);
            double[] output = decode(code);
            view.activate(2, output);

            // With sigmoid outputs and cross-entropy loss, each output's error is just output minus target.
            double[] outputErrors = new double[pattern.length];
            for (int k = 0; k < pattern.length; k++) {
                outputErrors[k] = output[k] - pattern[k];
            }
            view.error(2, outputErrors);
            // Each code neuron is blamed by every output it feeds, scaled by the slope of its sigmoid.
            double[] codeErrors = new double[code.length];
            for (int j = 0; j < code.length; j++) {
                double blame = 0.0;
                for (int k = 0; k < output.length; k++) {
                    blame += outputErrors[k] * decoder[k][j];
                }
                codeErrors[j] = blame * code[j] * (1.0 - code[j]);
            }
            view.error(1, codeErrors);

            // Update: move every weight against its share of the error.
            for (int k = 0; k < output.length; k++) {
                for (int j = 0; j < code.length; j++) {
                    decoder[k][j] -= rate * outputErrors[k] * code[j];
                }
                decoderBiases[k] -= rate * outputErrors[k];
            }
            for (int j = 0; j < code.length; j++) {
                for (int i = 0; i < pattern.length; i++) {
                    encoder[j][i] -= rate * codeErrors[j] * pattern[i];
                }
                encoderBiases[j] -= rate * codeErrors[j];
            }
            view.setWeights(2, decoder, decoderBiases);
            view.setWeights(1, encoder, encoderBiases);
        }
    }

    /** Mean cross-entropy per bit between each pattern and its reconstruction. */
    static double loss(Network network, double[][] patterns) {
        double total = 0.0;
        for (double[] pattern : patterns) {
            double[] output = network.decode(network.encode(pattern));
            for (int k = 0; k < pattern.length; k++) {
                double guess = Math.min(Math.max(output[k], 1e-12), 1.0 - 1e-12); // keep the logarithm finite when the network is certain
                if (pattern[k] == 1.0) {
                    total -= Fmath.log(guess);
                } else {
                    total -= Fmath.log(1.0 - guess);
                }
            }
        }
        return total / (patterns.length * patterns[0].length);
    }

    /** Move each pattern's point to its code: where the two middle neurons put it. */
    private static void showCodes(Network network, double[][] patterns, TracedPlane codes, List<Integer> points) {
        for (int p = 0; p < patterns.length; p++) {
            double[] code = network.encode(patterns[p]);
            codes.move(points.get(p), code[0], code[1]);
        }
    }

    private static String bitsOf(double[] pattern) {
        StringBuilder text = new StringBuilder();
        for (double bit : pattern) {
            text.append(bit == 1.0 ? '1' : '0');
        }
        return text.toString();
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Reconstructed");
        t.legend("rejected", "Not reconstructed");
        List<Json> rows = input.get("patterns").asList();
        double[][] patterns = new double[rows.size()][];
        for (int p = 0; p < rows.size(); p++) {
            List<Json> bits = rows.get(p).asList();
            patterns[p] = new double[bits.size()];
            for (int i = 0; i < bits.size(); i++) {
                patterns[p][i] = bits.get(i).asDouble();
            }
        }
        int size = patterns[0].length;
        Network network = new Network(size, 2, new Prng(input.get("seed").asLong()));
        List<String> bits = new ArrayList<>();
        for (int i = 0; i < size; i++) {
            bits.add("bit " + (i + 1));
        }
        TracedNet view = t.net("network", new int[] {size, 2, size}, bits, bits);
        view.setWeights(1, network.encoder, network.encoderBiases);
        view.setWeights(2, network.decoder, network.decoderBiases);

        // The code space: one point per pattern, at the outputs of the two middle neurons.
        TracedPlane codes = t.plane("codes", Json.parse(
                "{\"x_min\": 0, \"x_max\": 1, \"y_min\": 0, \"y_max\": 1, \"x_label\": \"code 1\", \"y_label\": \"code 2\"}"));
        List<Integer> points = new ArrayList<>();
        for (int p = 0; p < patterns.length; p++) {
            double[] code = network.encode(patterns[p]);
            int point = codes.add(code[0], code[1], bitsOf(patterns[p]), "dot");
            codes.group(point, p);
            points.add(point);
        }
        TracedPlot chart = t.plot("loss", List.of("loss"), "epoch", "cross-entropy per bit");
        chart.add("loss", 0, loss(network, patterns));

        int epochs = input.get("epochs").asInt();
        int every = input.get("every").asInt();
        double rate = input.get("rate").asDouble();
        for (int epoch = 1; epoch <= epochs; epoch++) {
            for (double[] pattern : patterns) {
                network.train(pattern, rate, view);
            }
            if (epoch == 1) {
                t.note("Later epochs repeat exactly these steps. From here on only the codes, the weights and the loss are shown");
                view.clear();
                t.pause(); // training goes on, but its steps are no longer recorded
            }
            if (epoch % every == 0 || epoch == epochs) {
                t.resume();
                t.set("epoch", epoch);
                view.setWeights(1, network.encoder, network.encoderBiases);
                view.setWeights(2, network.decoder, network.decoderBiases);
                showCodes(network, patterns, codes, points);
                chart.add("loss", epoch, loss(network, patterns));
                t.pause();
            }
        }
        t.resume();

        // Push each pattern through the trained network: is every bit of the copy on the right side of 1/2?
        List<String> names = new ArrayList<>();
        for (double[] pattern : patterns) {
            names.add(bitsOf(pattern));
        }
        TracedGrid reconstruction = t.table("reconstruction", names, bits);
        for (int p = 0; p < patterns.length; p++) {
            view.clear();
            view.activate(0, patterns[p]);
            double[] code = network.encode(patterns[p]);
            view.activate(1, code);
            double[] output = network.decode(code);
            view.activate(2, output);
            boolean right = true;
            for (int k = 0; k < size; k++) {
                reconstruction.setReal(p, k, output[k]);
                if ((output[k] >= 0.5) != (patterns[p][k] == 1.0)) {
                    right = false;
                }
            }
            codes.mark(points.get(p), right ? "done" : "rejected");
        }
    }
}
