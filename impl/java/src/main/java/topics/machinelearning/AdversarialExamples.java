// Adversarial examples: a small, well-aimed change to an input that flips a classifier's answer.
//
// A classifier is trained here on generated points (logistic regression, or a network with one hidden layer).
// Then one correctly classified point is moved by the fast gradient sign method: every coordinate changes by
// the same small amount, up or down according to the sign of the slope of the loss with respect to that
// coordinate. Steps of growing size are tried until the answer flips, and random steps of that size are
// tried for comparison.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class AdversarialExamples {
    private AdversarialExamples() {}

    /** The training points and their classes (0 or 1). */
    record Data(double[][] points, int[] labels) {}

    /**
     * Makes the training points.
     *
     * <p>"blobs": the classes alternate; class 1 is centred at +shift in every coordinate and class 0 at
     * -shift, with Gaussian noise of the given spread. "ring": points spread evenly over a square; class 1
     * inside a circle.
     */
    static Data makeData(Prng prng, Json spec, int dim) {
        int count = spec.get("count").asInt();
        double[][] points = new double[count][];
        int[] labels = new int[count];
        for (int k = 0; k < count; k++) {
            if (spec.get("kind").asString().equals("ring")) {
                double radius = spec.get("radius").asDouble();
                double x = 2.0 * prng.nextDouble() - 1.0;
                double y = 2.0 * prng.nextDouble() - 1.0;
                points[k] = new double[] {x, y};
                labels[k] = x * x + y * y < radius * radius ? 1 : 0;
            } else {
                int label = k % 2;
                double shift = spec.get("shift").asDouble();
                double centre = label == 1 ? shift : -shift;
                double[] point = new double[dim];
                for (int i = 0; i < dim; i++) {
                    double bump = prng.nextGaussian();
                    point[i] = centre + spec.get("spread").asDouble() * bump;
                }
                points[k] = point;
                labels[k] = label;
            }
        }
        return new Data(points, labels);
    }

    /** log(sigmoid(x)), arranged so that neither tail overflows. */
    static double logSigmoid(double x) {
        if (x >= 0.0) {
            return -Fmath.log(1.0 + Fmath.exp(-x));
        }
        return x - Fmath.log(1.0 + Fmath.exp(x));
    }

    /**
     * What the attack needs from a classifier: a score (above 0 means class 1), the slope of the loss with
     * respect to the input, and a way to train it.
     */
    interface Model {
        double score(double[] x);

        double[] inputSlope(double[] x, int label);

        void step(double[][] points, int[] labels, double rate);
    }

    /** Logistic regression: score = w·x + b, and the probability of class 1 is sigmoid(score). */
    static final class Logistic implements Model {
        final double[] weights;
        double bias = 0.0;

        Logistic(int dim) {
            weights = new double[dim];
        }

        @Override
        public double score(double[] x) {
            double total = bias;
            for (int i = 0; i < x.length; i++) {
                total += weights[i] * x[i];
            }
            return total;
        }

        /** The slope of the loss with respect to each coordinate of the input: (p - label)·w. */
        @Override
        public double[] inputSlope(double[] x, int label) {
            double error = Fmath.sigmoid(score(x)) - label;
            double[] slope = new double[weights.length];
            for (int i = 0; i < slope.length; i++) {
                slope[i] = error * weights[i];
            }
            return slope;
        }

        /** One step of gradient descent on the mean loss over all the points. */
        @Override
        public void step(double[][] points, int[] labels, double rate) {
            double[] slope = new double[weights.length];
            double biasSlope = 0.0;
            for (int k = 0; k < points.length; k++) {
                double error = Fmath.sigmoid(score(points[k])) - labels[k];
                for (int i = 0; i < slope.length; i++) {
                    slope[i] += error * points[k][i];
                }
                biasSlope += error;
            }
            int count = points.length;
            for (int i = 0; i < slope.length; i++) {
                weights[i] -= rate * slope[i] / count;
            }
            bias -= rate * biasSlope / count;
        }
    }

    /** One hidden layer of tanh units: score = v·tanh(W·x + c) + b. */
    static final class Network implements Model {
        private final double[][] w;
        private final double[] c;
        private final double[] v;
        private double bias = 0.0;

        Network(int dim, int hidden, Prng prng) {
            w = new double[hidden][dim];
            for (int j = 0; j < hidden; j++) {
                for (int i = 0; i < dim; i++) {
                    w[j][i] = prng.nextGaussian();
                }
            }
            c = new double[hidden];
            v = new double[hidden];
            for (int j = 0; j < hidden; j++) {
                v[j] = prng.nextGaussian() * 0.5;
            }
        }

        double[] hidden(double[] x) {
            double[] values = new double[c.length];
            for (int j = 0; j < c.length; j++) {
                double total = c[j];
                for (int i = 0; i < x.length; i++) {
                    total += w[j][i] * x[i];
                }
                values[j] = Fmath.tanh(total);
            }
            return values;
        }

        @Override
        public double score(double[] x) {
            double[] h = hidden(x);
            double total = bias;
            for (int j = 0; j < h.length; j++) {
                total += v[j] * h[j];
            }
            return total;
        }

        /** Backpropagation carried one step further than training needs: down to the input itself. */
        @Override
        public double[] inputSlope(double[] x, int label) {
            double[] h = hidden(x);
            double total = bias;
            for (int j = 0; j < h.length; j++) {
                total += v[j] * h[j];
            }
            double error = Fmath.sigmoid(total) - label;
            double[] slope = new double[x.length];
            for (int j = 0; j < h.length; j++) {
                double back = error * v[j] * (1.0 - h[j] * h[j]);
                for (int i = 0; i < x.length; i++) {
                    slope[i] += back * w[j][i];
                }
            }
            return slope;
        }

        /** One step of gradient descent on the mean loss over all the points. */
        @Override
        public void step(double[][] points, int[] labels, double rate) {
            int hidden = c.length;
            int dim = points[0].length;
            double[][] wSlope = new double[hidden][dim];
            double[] cSlope = new double[hidden];
            double[] vSlope = new double[hidden];
            double biasSlope = 0.0;
            for (int k = 0; k < points.length; k++) {
                double[] h = hidden(points[k]);
                double total = bias;
                for (int j = 0; j < hidden; j++) {
                    total += v[j] * h[j];
                }
                double error = Fmath.sigmoid(total) - labels[k];
                biasSlope += error;
                for (int j = 0; j < hidden; j++) {
                    vSlope[j] += error * h[j];
                    double back = error * v[j] * (1.0 - h[j] * h[j]);
                    cSlope[j] += back;
                    for (int i = 0; i < dim; i++) {
                        wSlope[j][i] += back * points[k][i];
                    }
                }
            }
            int count = points.length;
            for (int j = 0; j < hidden; j++) {
                v[j] -= rate * vSlope[j] / count;
                c[j] -= rate * cSlope[j] / count;
                for (int i = 0; i < dim; i++) {
                    w[j][i] -= rate * wSlope[j][i] / count;
                }
            }
            bias -= rate * biasSlope / count;
        }
    }

    /** The mean of -log(probability given to the true class). */
    static double meanLoss(Model model, Data data) {
        double total = 0.0;
        for (int k = 0; k < data.points().length; k++) {
            double score = model.score(data.points()[k]);
            total -= data.labels()[k] == 1 ? logSigmoid(score) : logSigmoid(-score);
        }
        return total / data.points().length;
    }

    static int predicts(Model model, double[] x) {
        return model.score(x) > 0.0 ? 1 : 0;
    }

    /** The probability the model gives to the point's true class, as a whole percentage. */
    static int trueClassPercent(Model model, double[] x, int label) {
        double score = model.score(x);
        return (int) (Fmath.sigmoid(label == 1 ? score : -score) * 100.0 + 0.5);
    }

    /**
     * A correctly classified point: the one nearest the boundary, the surest one, or the one in the middle.
     *
     * <p>Points are ranked by how far their score is from 0, ties going to the earlier point. Returns -1 if the
     * model gets every point wrong.
     */
    static int pickPoint(Model model, Data data, String rule) {
        double[][] points = data.points();
        List<Integer> ranked = new ArrayList<>();
        for (int k = 0; k < points.length; k++) {
            if (predicts(model, points[k]) == data.labels()[k]) {
                ranked.add(k);
            }
        }
        for (int a = 1; a < ranked.size(); a++) {
            int b = a;
            while (b > 0
                    && Math.abs(model.score(points[ranked.get(b)])) < Math.abs(model.score(points[ranked.get(b - 1)]))) {
                int held = ranked.get(b);
                ranked.set(b, ranked.get(b - 1));
                ranked.set(b - 1, held);
                b--;
            }
        }
        if (ranked.isEmpty()) {
            return -1;
        }
        if (rule.equals("nearest")) {
            return ranked.get(0);
        }
        if (rule.equals("surest")) {
            return ranked.get(ranked.size() - 1);
        }
        return ranked.get(ranked.size() / 2);
    }

    private static double sign(double x) {
        return x > 0.0 ? 1.0 : x < 0.0 ? -1.0 : 0.0;
    }

    /** The point with every coordinate changed by `size` in its given direction (+1, -1 or 0). */
    static double[] moved(double[] x, double[] directions, double size) {
        double[] there = new double[x.length];
        for (int i = 0; i < x.length; i++) {
            there[i] = x[i] + size * directions[i];
        }
        return there;
    }

    /** Up or down for each coordinate, by coin flip. */
    private static double[] randomSigns(Prng prng, int dim) {
        double[] signs = new double[dim];
        for (int i = 0; i < dim; i++) {
            signs[i] = prng.nextInt(2) == 1 ? 1.0 : -1.0;
        }
        return signs;
    }

    /** Where the line w·x + b = 0 crosses the edges of the picture: two points, unless it misses the picture. */
    private static List<double[]> boundaryLine(Logistic model, TracedPlane plane) {
        double wx = model.weights[0];
        double wy = model.weights[1];
        List<double[]> ends = new ArrayList<>();
        if (wy != 0.0) {
            for (double x : new double[] {plane.xMin(), plane.xMax()}) {
                double y = -(model.bias + wx * x) / wy;
                if (plane.yMin() <= y && y <= plane.yMax()) {
                    ends.add(new double[] {x, y});
                }
            }
        }
        if (wx != 0.0) {
            for (double y : new double[] {plane.yMin(), plane.yMax()}) {
                double x = -(model.bias + wy * y) / wx;
                if (plane.xMin() < x && x < plane.xMax()) {
                    ends.add(new double[] {x, y});
                }
            }
        }
        return ends.size() > 2 ? ends.subList(0, 2) : ends;
    }

    /** A value in hundredths, rounded half away from zero, so that it can be drawn as a bar. */
    private static int hundredths(double x) {
        double scaled = x * 100.0;
        return scaled >= 0.0 ? (int) (scaled + 0.5) : -(int) (-scaled + 0.5);
    }

    private static int[] allHundredths(double[] values) {
        int[] bars = new int[values.length];
        for (int i = 0; i < values.length; i++) {
            bars[i] = hundredths(values[i]);
        }
        return bars;
    }

    private static void attackRow(TracedGrid table, String label, double size, int percent, boolean flipped) {
        int row = table.addRow(label);
        table.setReal(row, 0, size);
        table.set(row, 1, percent);
        table.setText(row, 2, flipped ? "yes" : "no");
        if (flipped) {
            table.mark(row, 2, "target");
        }
    }

    private static List<double[]> segment(double[] from, double[] to) {
        return List.of(new double[] {from[0], from[1]}, new double[] {to[0], to[1]});
    }

    public static void run(Json input, Tracer t) {
        int dim = input.get("dim").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        Data data = makeData(prng, input.get("data"), dim);
        double[][] points = data.points();
        int[] labels = data.labels();
        boolean isNetwork = input.get("model").asString().equals("network");
        Model model = isNetwork ? new Network(dim, input.get("hidden").asInt(), prng) : new Logistic(dim);
        t.legend("target", "Flipped");
        t.legend("pivot", "The point attacked");
        t.legend("done", "Gradient-sign step");
        t.legend("visited", "Random step");

        boolean flat = dim == 2; // two inputs can be drawn as a picture; more are drawn as bars
        TracedPlane plane = null;
        List<Integer> dots = new ArrayList<>();
        if (flat) {
            plane = t.plane("points", input.get("plane"));
            for (int k = 0; k < points.length; k++) {
                dots.add(plane.add(points[k][0], points[k][1], null, labels[k] == 1 ? "diamond" : "dot"));
            }
        }
        TracedPlot chart = t.plot("loss", List.of("loss"), "epoch", "training loss");
        chart.add("loss", 0, meanLoss(model, data));
        int epochs = input.get("epochs").asInt();
        int every = input.get("every").asInt();
        double rate = input.get("rate").asDouble();
        for (int epoch = 1; epoch <= epochs; epoch++) {
            model.step(points, labels, rate);
            if (epoch % every == 0 || epoch == epochs) {
                chart.add("loss", epoch, meanLoss(model, data));
            }
        }
        int right = 0;
        for (int k = 0; k < points.length; k++) {
            if (predicts(model, points[k]) == labels[k]) {
                right++;
            }
        }
        t.set("training accuracy %", (int) (right * 100.0 / points.length + 0.5));
        if (flat) {
            plane.setField(33, 33, (x, y) -> Fmath.sigmoid(model.score(new double[] {x, y})), false);
            if (model instanceof Logistic line) {
                List<double[]> ends = boundaryLine(line, plane);
                if (ends.size() == 2) {
                    plane.path("boundary", ends, false, null);
                }
            }
        }

        int target = pickPoint(model, data, input.get("pick").asString());
        if (target < 0) {
            t.note("The classifier gets every point wrong: there is no correct answer to flip");
            return;
        }
        double[] point = points[target];
        int label = labels[target];
        double[] slope = model.inputSlope(point, label);
        double[] directions = new double[dim];
        for (int i = 0; i < dim; i++) {
            directions[i] = sign(slope[i]);
        }
        TracedGrid table = t.table("attack", List.of(), List.of("step size", "true class %", "flipped"));
        int before = trueClassPercent(model, point, label);
        t.set("true class % before", before);
        TracedArray inputs = null;
        if (flat) {
            plane.mark(dots.get(target), "pivot");
            t.note("The point attacked is a class " + label + " point the classifier gives " + before
                    + "% to; the loss rises fastest along the gradient's signs");
        } else {
            inputs = t.array("input x 100", allHundredths(point));
            t.note("A class " + label + " point with " + dim + " inputs, given " + before
                    + "%; each bar is one input, in hundredths");
        }

        // Try steps of growing size along the signs of the gradient until the answer flips.
        double found = 0.0;
        int foundHundredths = 0; // the step size as a whole number of hundredths, for the notes
        int mark = -1;
        for (Json entry : input.get("sizes").asList()) {
            int step = entry.asInt();
            double size = step / 100.0;
            double[] there = moved(point, directions, size);
            boolean flipped = predicts(model, there) != label;
            attackRow(table, "sign step", size, trueClassPercent(model, there, label), flipped);
            if (flat) {
                if (mark < 0) {
                    mark = plane.add(there[0], there[1], "moved", label == 1 ? "diamond" : "dot");
                } else {
                    plane.move(mark, there[0], there[1]);
                }
                plane.path("sign step", segment(point, there), false, "done");
            }
            if (flipped) {
                found = size;
                foundHundredths = step;
                if (flat) {
                    plane.mark(mark, "target");
                }
                break;
            }
        }
        if (foundHundredths == 0) {
            t.note("None of these step sizes flips the answer: this point is too far from the boundary for them");
            return;
        }
        t.set("smallest step that flips", found);

        TracedPlot walk = null;
        if (!flat) {
            // Change the inputs one at a time and watch the score: every change pushes it the same way.
            walk = t.plot("score", List.of("sign step", "random step"), "inputs changed", "score (below 0 is class 0)");
            double[] current = point.clone();
            walk.add("sign step", 0, model.score(current));
            for (int i = 0; i < dim; i++) {
                current[i] = point[i] + found * directions[i];
                inputs.set(i, hundredths(current[i]));
                walk.add("sign step", i + 1, model.score(current));
            }
        }

        int tries = input.get("random").asInt();
        int flips = 0;
        for (int k = 0; k < tries; k++) {
            double[] signs = randomSigns(prng, dim);
            double[] there = moved(point, signs, found);
            boolean flipped = predicts(model, there) != label;
            if (flipped) {
                flips++;
            }
            if (flat) {
                attackRow(table, "random " + (k + 1), found, trueClassPercent(model, there, label), flipped);
                plane.path("random " + (k + 1), segment(point, there), false, "visited");
            } else if (k == 0) {
                double[] current = point.clone();
                walk.add("random step", 0, model.score(current));
                for (int i = 0; i < dim; i++) {
                    current[i] = there[i];
                    walk.add("random step", i + 1, model.score(current));
                }
            }
        }
        if (tries > 0) {
            t.set("random steps tried", tries);
            t.set("random steps that flipped", flips);
        }
        if (!flat && tries > 0) {
            t.note("Each input moved by " + foundHundredths + " hundredths; all " + dim
                    + " changes push the score the same way and add up. Of " + tries
                    + " random steps of the same size, " + flips + " flipped the answer");
        } else if (!flat) {
            t.note("Each input moved by " + foundHundredths + " hundredths; all " + dim
                    + " changes push the score the same way and add up");
        } else if (tries > 0 && flips == 0) {
            t.note("None of " + tries + " random steps of the same size flips the answer, though with only two"
                    + " coordinates about one in four would by chance");
        } else if (tries > 0) {
            t.note((tries - flips) + " of " + tries + " random steps of the same size leave the answer alone; with only"
                    + " two coordinates, one random choice of signs in four is the gradient's own");
        } else {
            t.note("A step of " + foundHundredths
                    + " hundredths per coordinate is enough to carry the point across the boundary");
        }
    }
}
