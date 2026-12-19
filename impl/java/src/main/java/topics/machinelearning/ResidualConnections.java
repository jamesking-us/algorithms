// Residual connections and normalisation: what lets a deep, narrow network train at all.
//
// One network, three wirings, the same starting weights. Plain: each layer replaces the signal,
// h = ReLU(W·h + b). Residual: each layer adds to it, h = h + ReLU(W·h + b). Residual with normalisation:
// the layer reads the signal rescaled to size 1, h = h + ReLU(W·(h / rms(h)) + b). Gradient descent with
// momentum fits a curve; the bars show how much of the error signal reaches each layer on the way back.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ResidualConnections {
    private ResidualConnections() {}

    /** A loss above this (or not a number) means training has blown up. */
    static final double LIMIT = 10000.0;

    /** A loss below this counts as having fitted the curve. */
    static final double FITTED = 0.02;

    /** A first layer whose bar is this low (percent of the largest) gets next to no error signal. */
    static final int STARVED = 5;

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

    /** What one forward pass leaves behind: the signal after each layer, and each layer's input and output. */
    static final class Pass {
        /** streams.get(k) is the signal entering layer k; the last one feeds the output. */
        final List<double[]> streams = new ArrayList<>();
        /** The size each layer divided its input by (1 unless normalising). */
        final List<Double> sizes = new ArrayList<>();
        /** What each layer read. */
        final List<double[]> reads = new ArrayList<>();
        /** What each layer computed. */
        final List<double[]> branches = new ArrayList<>();
        double output = 0.0;
    }

    /** One number in, `depth` layers of `width` units, one number out. */
    static final class DeepNetwork {
        final int depth;
        final int width;
        final String wiring;
        final double[] wIn;
        final double[] bIn;
        final double[][][] weights;
        final double[][] biases;
        final double[] wOut;
        double bOut = 0.0;
        // One velocity per parameter, for momentum.
        final double[] vWIn;
        final double[] vBIn;
        final double[][][] vWeights;
        final double[][] vBiases;
        final double[] vWOut;
        double vBOut = 0.0;

        DeepNetwork(int depth, int width, String wiring, Prng prng, double scale) {
            this.depth = depth;
            this.width = width;
            this.wiring = wiring;
            wIn = new double[width];
            for (int i = 0; i < width; i++) {
                wIn[i] = prng.nextGaussian();
            }
            bIn = new double[width];
            weights = new double[depth][width][width];
            for (int layer = 0; layer < depth; layer++) {
                for (int j = 0; j < width; j++) {
                    for (int i = 0; i < width; i++) {
                        weights[layer][j][i] = prng.nextGaussian() * scale;
                    }
                }
            }
            biases = new double[depth][width];
            wOut = new double[width];
            for (int i = 0; i < width; i++) {
                wOut[i] = prng.nextGaussian() * 0.5;
            }
            vWIn = new double[width];
            vBIn = new double[width];
            vWeights = new double[depth][width][width];
            vBiases = new double[depth][width];
            vWOut = new double[width];
        }

        /** Run one input through the network, keeping what the backward pass will need. */
        Pass forward(double x) {
            Pass run = new Pass();
            double[] h = new double[width];
            for (int i = 0; i < width; i++) {
                h[i] = wIn[i] * x + bIn[i];
            }
            run.streams.add(h);
            for (int layer = 0; layer < depth; layer++) {
                double size = 1.0;
                double[] read = h;
                if (wiring.equals("residual+norm")) {
                    double total = 0.0;
                    for (int i = 0; i < width; i++) {
                        total += h[i] * h[i];
                    }
                    size = squareRoot(total / width + 1e-6);
                    read = new double[width];
                    for (int i = 0; i < width; i++) {
                        read[i] = h[i] / size;
                    }
                }
                double[] branch = new double[width];
                for (int j = 0; j < width; j++) {
                    double total = biases[layer][j];
                    for (int i = 0; i < width; i++) {
                        total += weights[layer][j][i] * read[i];
                    }
                    branch[j] = total > 0.0 ? total : 0.0;
                }
                run.sizes.add(size);
                run.reads.add(read);
                run.branches.add(branch);
                if (wiring.equals("plain")) {
                    h = branch;
                } else {
                    double[] next = new double[width];
                    for (int i = 0; i < width; i++) {
                        next[i] = h[i] + branch[i];
                    }
                    h = next;
                }
                run.streams.add(h);
            }
            double total = bOut;
            for (int i = 0; i < width; i++) {
                total += wOut[i] * h[i];
            }
            run.output = total;
            return run;
        }

        double predict(double x) {
            return forward(x).output;
        }
    }

    /** The slope of the loss for every parameter, summed over the examples, and the error signal per layer. */
    static final class Slopes {
        final double[] wIn;
        final double[] bIn;
        final double[][][] weights;
        final double[][] biases;
        final double[] wOut;
        double bOut = 0.0;
        /** The mean size of the error arriving at each layer's units. */
        final double[] signal;
        double loss = 0.0;

        Slopes(int depth, int width) {
            wIn = new double[width];
            bIn = new double[width];
            weights = new double[depth][width][width];
            biases = new double[depth][width];
            wOut = new double[width];
            signal = new double[depth];
        }
    }

    /** Backpropagation over all the examples: the mean squared error and its slope for every parameter. */
    static Slopes backward(DeepNetwork net, double[] xs, double[] ys) {
        Slopes slopes = new Slopes(net.depth, net.width);
        int count = xs.length;
        int width = net.width;
        for (int k = 0; k < count; k++) {
            Pass run = net.forward(xs[k]);
            double error = run.output - ys[k];
            slopes.loss += error * error / count;
            double dOut = 2.0 * error / count;
            slopes.bOut += dOut;
            double[] last = run.streams.get(net.depth);
            double[] dStream = new double[width]; // the slope of the loss for the signal leaving the current layer
            for (int i = 0; i < width; i++) {
                slopes.wOut[i] += dOut * last[i];
                dStream[i] = dOut * net.wOut[i];
            }
            for (int layer = net.depth - 1; layer >= 0; layer--) {
                // Through the ReLU: a unit that is switched off passes nothing back.
                double[] branch = run.branches.get(layer);
                double[] dBranch = new double[width];
                for (int j = 0; j < width; j++) {
                    dBranch[j] = branch[j] > 0.0 ? dStream[j] : 0.0;
                }
                double[] read = run.reads.get(layer);
                double[] dRead = new double[width];
                for (int j = 0; j < width; j++) {
                    slopes.signal[layer] += Math.abs(dBranch[j]) / width;
                    slopes.biases[layer][j] += dBranch[j];
                    for (int i = 0; i < width; i++) {
                        slopes.weights[layer][j][i] += dBranch[j] * read[i];
                        dRead[i] += dBranch[j] * net.weights[layer][j][i];
                    }
                }
                if (net.wiring.equals("residual+norm")) {
                    // Through h / rms(h): the part of the slope along h itself is removed.
                    double[] h = run.streams.get(layer);
                    double size = run.sizes.get(layer);
                    double along = 0.0;
                    for (int i = 0; i < width; i++) {
                        along += dRead[i] * h[i];
                    }
                    for (int i = 0; i < width; i++) {
                        dRead[i] = dRead[i] / size - h[i] * along / (width * size * size * size);
                    }
                }
                if (net.wiring.equals("plain")) {
                    dStream = dRead;
                } else {
                    // The skip connection: the slope passes straight through, and the layer's own share is added.
                    for (int i = 0; i < width; i++) {
                        dStream[i] = dStream[i] + dRead[i];
                    }
                }
            }
            for (int i = 0; i < width; i++) {
                slopes.wIn[i] += dStream[i] * xs[k];
                slopes.bIn[i] += dStream[i];
            }
        }
        return slopes;
    }

    /** One step of gradient descent with momentum on every parameter. */
    static void update(DeepNetwork net, Slopes slopes, double rate, double momentum) {
        int width = net.width;
        for (int i = 0; i < width; i++) {
            net.vWIn[i] = momentum * net.vWIn[i] - rate * slopes.wIn[i];
            net.wIn[i] += net.vWIn[i];
            net.vBIn[i] = momentum * net.vBIn[i] - rate * slopes.bIn[i];
            net.bIn[i] += net.vBIn[i];
            net.vWOut[i] = momentum * net.vWOut[i] - rate * slopes.wOut[i];
            net.wOut[i] += net.vWOut[i];
        }
        net.vBOut = momentum * net.vBOut - rate * slopes.bOut;
        net.bOut += net.vBOut;
        for (int layer = 0; layer < net.depth; layer++) {
            for (int j = 0; j < width; j++) {
                net.vBiases[layer][j] = momentum * net.vBiases[layer][j] - rate * slopes.biases[layer][j];
                net.biases[layer][j] += net.vBiases[layer][j];
                for (int i = 0; i < width; i++) {
                    net.vWeights[layer][j][i] =
                            momentum * net.vWeights[layer][j][i] - rate * slopes.weights[layer][j][i];
                    net.weights[layer][j][i] += net.vWeights[layer][j][i];
                }
            }
        }
    }

    /** The mean size of the signal leaving the last layer, as a percentage of its size entering the first. */
    static int forwardGrowth(DeepNetwork net, double[] xs) {
        double first = 0.0;
        double last = 0.0;
        for (double x : xs) {
            Pass run = net.forward(x);
            for (int i = 0; i < net.width; i++) {
                first += Math.abs(run.streams.get(0)[i]);
                last += Math.abs(run.streams.get(net.depth)[i]);
            }
        }
        if (first == 0.0) {
            return 0;
        }
        return (int) (last / first * 100.0 + 0.5);
    }

    /** Each layer's error signal as a percentage of the largest; only the bars that change are rewritten. */
    private static void showSignal(double[] signal, TracedArray bars) {
        double largest = 0.0;
        for (double value : signal) {
            if (value > largest) {
                largest = value;
            }
        }
        for (int layer = 0; layer < signal.length; layer++) {
            int share = largest > 0.0 ? (int) (signal[layer] / largest * 100.0 + 0.5) : 0;
            if (bars.peek(layer) != share) {
                bars.set(layer, share);
            }
        }
    }

    private static double clamp(double value, double low, double high) {
        return value < low ? low : value > high ? high : value;
    }

    public static void run(Json input, Tracer t) {
        int depth = input.get("depth").asInt();
        String wiring = input.get("wiring").asString();
        int count = input.get("points").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        DeepNetwork net = new DeepNetwork(depth, input.get("width").asInt(), wiring, prng, input.get("start").asDouble());
        double[] xs = new double[count];
        double[] ys = new double[count];
        for (int k = 0; k < count; k++) {
            xs[k] = -1.0 + 2.0 * k / (count - 1);
            ys[k] = Fmath.sin(Fmath.PI * xs[k]);
        }

        t.legend("target", "The network's curve");
        TracedPlane plane = t.plane("fit", input.get("plane"));
        double low = plane.yMin();
        double high = plane.yMax();
        for (int k = 0; k < count; k++) {
            plane.add(xs[k], ys[k]);
        }
        TracedArray bars = t.array("error signal per layer", new int[depth]);
        bars.pointer("nearest the input", 0);
        bars.pointer("nearest the output", depth - 1);
        int epochs = input.get("epochs").asInt();
        TracedPlot chart = t.plot("loss", List.of("loss", "fitted below this"), "epoch", "mean squared error");
        chart.add("fitted below this", 0, FITTED);
        chart.add("fitted below this", epochs, FITTED);
        double rate = input.get("rate").asDouble();
        double momentum = input.get("momentum").asDouble();
        t.set("wiring", wiring);
        t.set("rate", rate);
        int growth = forwardGrowth(net, xs);
        t.set("signal after the last layer, % of the first", growth);
        if (growth <= 2 && wiring.equals("plain")) {
            t.note("The signal has all but faded out by the last layer; the error signal fades the same way on its way back");
        } else if (growth >= 300 && wiring.equals("residual")) {
            t.note("Every layer adds to the signal it reads, so the signal grows from layer to layer, and so does the error coming back");
        } else if (wiring.equals("residual+norm")) {
            t.note("Every layer reads the signal rescaled to size 1, so what it adds does not grow with the signal");
        }

        int every = input.get("every").asInt();
        double firstLoss = 0.0;
        double lastLoss = 0.0;
        int silent = 0; // layers that no error signal entered at all in the last pass
        for (int epoch = 0; epoch <= epochs; epoch++) {
            Slopes slopes = backward(net, xs, ys);
            if (!(slopes.loss <= LIMIT)) {
                t.set("epoch", epoch);
                t.note("The loss has passed " + (int) LIMIT + " at epoch " + epoch
                        + ": the steps are throwing the weights further out each time");
                return;
            }
            if (epoch == 0) {
                firstLoss = slopes.loss;
            }
            lastLoss = slopes.loss;
            silent = 0;
            for (double value : slopes.signal) {
                if (value == 0.0) {
                    silent++;
                }
            }
            if (epoch % every == 0 || epoch == epochs) {
                t.set("epoch", epoch);
                t.set("loss x 1000", (int) (slopes.loss * 1000.0 + 0.5));
                chart.add("loss", epoch, slopes.loss);
                showSignal(slopes.signal, bars);
                List<double[]> curve = new ArrayList<>();
                for (double x : xs) {
                    curve.add(new double[] {x, clamp(net.predict(x), low, high)});
                }
                plane.path("curve", curve, false, "target");
            }
            if (epoch < epochs) {
                update(net, slopes, rate, momentum);
            }
        }

        if (lastLoss > 0.5 * firstLoss && bars.peek(0) <= STARVED) {
            t.note("The loss has hardly moved: almost no error signal reaches the early layers, so they never learn");
        } else if (lastLoss > 0.5 * firstLoss) {
            t.note("The loss has hardly moved in these epochs");
        } else if (lastLoss < FITTED && silent > 0 && !wiring.equals("plain")) {
            t.note("The curve is fitted. Layers with every unit switched off (the empty bars): " + silent + " of "
                    + depth + ". The skip connection carries the signal past them");
        } else if (lastLoss < FITTED) {
            t.note("The curve is fitted");
        } else {
            t.note("The loss has fallen, but the curve is not fitted yet");
        }
    }
}
