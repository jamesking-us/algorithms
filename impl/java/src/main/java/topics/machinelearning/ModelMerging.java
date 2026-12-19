// Model merging and task vectors: combine two fine-tuned copies of one model by doing arithmetic on their weights.
//
// A small network with two outputs ("heads", one per task) is first trained on a general task: the base. One copy
// is fine-tuned on task A, which trains head A and the shared hidden layer; another copy on task B. A task vector is
// what fine-tuning added: fine-tuned weights minus base weights. Merging adds both task vectors to the base, scaled
// by one number; scaling by one half is the plain average of the two copies. Without a shared base there are no task
// vectors, and the plain average of two separately trained networks is tried instead.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ModelMerging {
    private ModelMerging() {}

    /** The tasks: which points of the square from -1 to 1 are class 1. */
    static int label(String rule, double x, double y) {
        switch (rule) {
            case "band":
                return -0.4 < x && x < 0.4 ? 1 : 0;
            case "stripe":
                return -0.4 < y && y < 0.4 ? 1 : 0;
            case "circle":
                return x * x + y * y < 0.45 ? 1 : 0;
            case "cross":
                return x * y > 0.0 ? 1 : 0;
            default:
                return x > -0.2 && y > -0.2 ? 1 : 0; // "corner"
        }
    }

    static List<double[]> makePoints(Prng prng, int count) {
        List<double[]> points = new ArrayList<>();
        for (int n = 0; n < count; n++) {
            double x = prng.nextDouble() * 2.0 - 1.0;
            double y = prng.nextDouble() * 2.0 - 1.0;
            points.add(new double[] {x, y});
        }
        return points;
    }

    /**
     * Two inputs, `hidden` tanh neurons, two sigmoid outputs. All the weights are kept in one flat list, in order: the
     * hidden weights (from x, from y) for each neuron, the hidden biases, head 0's weights, head 1's weights, and the
     * two head biases. Merging is arithmetic on such lists.
     */
    static final class Model {
        final int hidden;
        final double[] weights;

        Model(int hidden, double[] weights) {
            this.hidden = hidden;
            this.weights = weights;
        }

        /** Where the weight from hidden neuron j to a head is kept. */
        int headWeight(int head, int j) {
            return 3 * hidden + head * hidden + j;
        }

        int headBias(int head) {
            return 5 * hidden + head;
        }

        double[] hiddenOutputs(double x, double y) {
            double[] values = new double[hidden];
            for (int j = 0; j < hidden; j++) {
                values[j] = Fmath.tanh(weights[2 * hidden + j] + weights[2 * j] * x + weights[2 * j + 1] * y);
            }
            return values;
        }

        /** The probability a head gives to class 1. */
        double output(int head, double x, double y) {
            double[] values = hiddenOutputs(x, y);
            double total = weights[headBias(head)];
            for (int j = 0; j < hidden; j++) {
                total += weights[headWeight(head, j)] * values[j];
            }
            return Fmath.sigmoid(total);
        }
    }

    /** Weights drawn evenly from -scale to scale, biases at zero. */
    static Model randomModel(int hidden, double scale, Prng prng) {
        double[] weights = new double[5 * hidden + 2];
        for (int k = 0; k < 2 * hidden; k++) {
            weights[k] = (prng.nextDouble() * 2.0 - 1.0) * scale;
        }
        for (int k = 3 * hidden; k < 5 * hidden; k++) {
            weights[k] = (prng.nextDouble() * 2.0 - 1.0) * scale;
        }
        return new Model(hidden, weights);
    }

    /**
     * A copy trained by full-batch gradient descent on the cross-entropy of the heads listed. A head not listed is not
     * trained, but it still sees the hidden layer change under it.
     */
    static Model trained(Model model, List<double[]> points, List<String> rules, int[] heads, int epochs, double rate) {
        Model copy = new Model(model.hidden, model.weights.clone());
        int h = copy.hidden;
        double[] w = copy.weights;
        for (int epoch = 0; epoch < epochs; epoch++) {
            double[] slopes = new double[w.length];
            for (double[] point : points) {
                double x = point[0];
                double y = point[1];
                double[] values = copy.hiddenOutputs(x, y);
                double[] back = new double[h];
                for (int head : heads) {
                    double total = w[copy.headBias(head)];
                    for (int j = 0; j < h; j++) {
                        total += w[copy.headWeight(head, j)] * values[j];
                    }
                    double error = Fmath.sigmoid(total) - label(rules.get(head), x, y);
                    slopes[copy.headBias(head)] += error;
                    for (int j = 0; j < h; j++) {
                        slopes[copy.headWeight(head, j)] += error * values[j];
                        back[j] += error * w[copy.headWeight(head, j)];
                    }
                }
                for (int j = 0; j < h; j++) {
                    double signal = back[j] * (1.0 - values[j] * values[j]);
                    slopes[2 * j] += signal * x;
                    slopes[2 * j + 1] += signal * y;
                    slopes[2 * h + j] += signal;
                }
            }
            for (int k = 0; k < w.length; k++) {
                w[k] -= rate * slopes[k] / points.size();
            }
        }
        return copy;
    }

    static int accuracy(Model model, int head, String rule, List<double[]> points) {
        int right = 0;
        for (double[] point : points) {
            if ((model.output(head, point[0], point[1]) >= 0.5) == (label(rule, point[0], point[1]) == 1)) {
                right++;
            }
        }
        return 100 * right / points.size();
    }

    /** base + scale · ((a - base) + (b - base)): both task vectors added to the base. */
    static Model combined(Model base, Model a, Model b, double scale) {
        double[] weights = new double[base.weights.length];
        for (int k = 0; k < weights.length; k++) {
            weights[k] = base.weights[k]
                    + scale * ((a.weights[k] - base.weights[k]) + (b.weights[k] - base.weights[k]));
        }
        return new Model(base.hidden, weights);
    }

    static Model averaged(Model a, Model b) {
        double[] weights = new double[a.weights.length];
        for (int k = 0; k < weights.length; k++) {
            weights[k] = (a.weights[k] + b.weights[k]) / 2.0;
        }
        return new Model(a.hidden, weights);
    }

    /** Newton's method for the square root: the same steps in every language. */
    static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double guess = x > 1.0 ? x : 1.0;
        for (int n = 0; n < 80; n++) {
            double better = 0.5 * (guess + x / guess);
            if (better >= guess) {
                break;
            }
            guess = better;
        }
        return guess;
    }

    /** A non-negative number as text with two decimals, the same in every language. */
    static String twoPlaces(double x) {
        int hundredths = (int) (x * 100.0 + 0.5);
        return (hundredths / 100) + "." + (hundredths / 10 % 10) + (hundredths % 10);
    }

    /** The cosine of the angle between the two task vectors: 0 when they change unrelated weights. */
    static double cosine(Model base, Model a, Model b) {
        double dot = 0.0;
        double lengthA = 0.0;
        double lengthB = 0.0;
        for (int k = 0; k < base.weights.length; k++) {
            double da = a.weights[k] - base.weights[k];
            double db = b.weights[k] - base.weights[k];
            dot += da * db;
            lengthA += da * da;
            lengthB += db * db;
        }
        if (lengthA == 0.0 || lengthB == 0.0) {
            return 0.0;
        }
        return dot / (squareRoot(lengthA) * squareRoot(lengthB));
    }

    /** The table of models and the two planes, each showing one head's output over the square. */
    private static final class Board {
        private final List<String> tasks;
        private final List<double[]> test;
        private final List<TracedPlane> planes = new ArrayList<>();
        final TracedGrid table;

        Board(Tracer t, List<String> rows, List<String> tasks, List<double[]> training, List<double[]> test, Json spec) {
            this.tasks = tasks;
            this.test = test;
            table = t.table("models", rows, List.of("task A (" + tasks.get(0) + ") %", "task B (" + tasks.get(1) + ") %"));
            for (int head = 0; head < 2; head++) {
                TracedPlane plane = t.plane("task " + "AB".charAt(head) + ": " + tasks.get(head), spec);
                for (double[] point : training) {
                    int dot = plane.add(point[0], point[1]);
                    plane.group(dot, label(tasks.get(head), point[0], point[1]));
                }
                planes.add(plane);
            }
        }

        /** Draw both heads' outputs and fill the model's row with its test accuracy on each task. */
        int[] show(Model model, int row) {
            int[] scores = new int[2];
            for (int head = 0; head < 2; head++) {
                int which = head;
                planes.get(head).setField(21, 21, (x, y) -> model.output(which, x, y), false, 0.0, 1.0);
                int score = accuracy(model, head, tasks.get(head), test);
                table.set(row, head, score);
                scores[head] = score;
            }
            return scores;
        }
    }

    private static List<String> strings(Json values) {
        List<String> out = new ArrayList<>();
        for (Json value : values.asList()) {
            out.add(value.asString());
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        Prng prng = new Prng(input.get("seed").asLong());
        List<double[]> training = makePoints(prng, input.get("train").asInt());
        List<double[]> test = makePoints(prng, input.get("test").asInt());
        int hidden = input.get("hidden").asInt();
        double scale = input.get("scale").asDouble();
        double rate = input.get("rate").asDouble();
        List<String> general = strings(input.get("pretrain"));
        List<String> tasks = strings(input.get("tasks"));
        boolean shared = input.get("shared_base").asBoolean();
        int pretrainEpochs = input.get("pretrain_epochs").asInt();
        int tuneEpochs = input.get("tune_epochs").asInt();
        t.legend("done", "Merged model");
        t.legend("rejected", "Merge failed");

        if (!shared) {
            Board board = new Board(t, List.of("start 1, general", "start 2, general", "1 tuned on A", "2 tuned on B", "average"),
                    tasks, training, test, input.get("plane"));
            Model first = trained(randomModel(hidden, scale, prng), training, general, new int[] {0, 1}, pretrainEpochs, rate);
            board.show(first, 0);
            Model second = trained(randomModel(hidden, scale, prng), training, general, new int[] {0, 1}, pretrainEpochs, rate);
            board.show(second, 1);
            t.note("Two networks trained on the same general task (" + general.get(0) + " and " + general.get(1)
                    + ") from different random starts");
            Model tunedA = trained(first, training, tasks, new int[] {0}, tuneEpochs, rate);
            int bestA = board.show(tunedA, 2)[0];
            Model tunedB = trained(second, training, tasks, new int[] {1}, tuneEpochs, rate);
            int bestB = board.show(tunedB, 3)[1];
            int[] merged = board.show(averaged(tunedA, tunedB), 4);
            if (merged[0] < bestA - 10) {
                board.table.mark(4, 0, "rejected");
            }
            if (merged[1] < bestB - 10) {
                board.table.mark(4, 1, "rejected");
            }
            t.note("Averaging their weights gives " + merged[0] + "% on task A and " + merged[1] + "% on task B, against "
                    + bestA + "% and " + bestB + "% for the two tuned networks: hidden neuron 3 of one network has nothing"
                    + " to do with neuron 3 of the other, so their average is neither");
            return;
        }

        Board board = new Board(t, List.of("base", "tuned on A", "tuned on B", "average", "task arithmetic"), tasks,
                training, test, input.get("plane"));
        Model base = trained(randomModel(hidden, scale, prng), training, general, new int[] {0, 1}, pretrainEpochs, rate);
        board.show(base, 0);
        t.note("The base: both heads trained on a general task (" + general.get(0) + " and " + general.get(1) + ") for "
                + pretrainEpochs + " epochs");
        Model tunedA = trained(base, training, tasks, new int[] {0}, tuneEpochs, rate);
        int bestA = board.show(tunedA, 1)[0];
        t.note("A copy fine-tuned on task A only (" + tasks.get(0) + "): " + bestA + "% on it");
        Model tunedB = trained(base, training, tasks, new int[] {1}, tuneEpochs, rate);
        int bestB = board.show(tunedB, 2)[1];
        t.note("Another copy fine-tuned on task B only (" + tasks.get(1) + "): " + bestB + "% on it");
        t.set("cosine of task vectors", cosine(base, tunedA, tunedB));

        TracedPlot chart = t.plot("scaled task vectors", List.of("task A", "task B"), "scale", "test accuracy %",
                new PlotOptions().yRange(0, 100));
        chart.reference("tuned on A", bestA);
        chart.reference("tuned on B", bestB);
        // The scale is chosen by accuracy on the training points; the test points are kept for judging the result.
        double chosen = 0.0;
        int chosenFit = -1;
        for (Json value : input.get("scales").asList()) {
            double scaling = value.asDouble();
            Model model = combined(base, tunedA, tunedB, scaling);
            chart.add("task A", scaling, accuracy(model, 0, tasks.get(0), test));
            chart.add("task B", scaling, accuracy(model, 1, tasks.get(1), test));
            int fit = accuracy(model, 0, tasks.get(0), training) + accuracy(model, 1, tasks.get(1), training);
            if (fit > chosenFit) {
                chosenFit = fit;
                chosen = scaling;
            }
        }
        int[] average = board.show(combined(base, tunedA, tunedB, 0.5), 3);
        t.note("The average of the two copies is the base plus half of each task vector: " + average[0] + "% and "
                + average[1] + "%");
        t.set("chosen scale", chosen);
        int[] merged = board.show(combined(base, tunedA, tunedB, chosen), 4);
        int worst = Math.min(merged[0] - bestA, merged[1] - bestB);
        for (int head = 0; head < 2; head++) {
            board.table.mark(4, head, worst >= -5 ? "done" : "rejected");
        }
        if (worst >= -5) {
            t.note("Base + " + twoPlaces(chosen) + " x (both task vectors), the scale picked on the training points: "
                    + merged[0] + "% and " + merged[1] + "%, within 5 points of each fine-tuned copy on its own task, in"
                    + " one set of weights");
        } else {
            t.note("Base + " + twoPlaces(chosen) + " x (both task vectors): " + merged[0] + "% and " + merged[1]
                    + "%. Both tasks pull on the same hidden neurons, and the merge costs up to " + (-worst)
                    + " points against the fine-tuned copies");
        }
    }
}
