// Stochastic gradient descent: fit a line by stepping on the slope of a few random points at a time, beside
// full-batch descent.
package topics.optimization;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class StochasticGradientDescent {
    private StochasticGradientDescent() {}

    /** The average squared vertical distance from the points to the line y = w·x + b, over all the data. */
    public static double meanSquaredError(double[] xs, double[] ys, double w, double b) {
        double total = 0.0;
        for (int i = 0; i < xs.length; i++) {
            double residual = (w * xs[i] + b) - ys[i];
            total += residual * residual;
        }
        return total / xs.length;
    }

    /** The slope of the mean squared error over the points in {@code batch} only, as {w, b}: an estimate of the full slope. */
    public static double[] gradient(double[] xs, double[] ys, List<Integer> batch, double w, double b) {
        double sumW = 0.0;
        double sumB = 0.0;
        for (int i : batch) {
            double residual = (w * xs[i] + b) - ys[i];
            sumW += residual * xs[i];
            sumB += residual;
        }
        return new double[] {2.0 * sumW / batch.size(), 2.0 * sumB / batch.size()};
    }

    /** The two ends of y = w·x + b at the left and right edges of the plane. */
    private static List<double[]> line(TracedPlane plane, double w, double b) {
        return List.of(new double[] {plane.xMin(), w * plane.xMin() + b}, new double[] {plane.xMax(), w * plane.xMax() + b});
    }

    /** Train both fits for {@code epochs} passes over the data. */
    public static void train(TracedPlane plane, TracedPlot chart, Tracer t, double[] xs, double[] ys, double rate,
            double decay, int batchSize, int epochs, Prng prng) {
        int n = xs.length;
        List<Integer> every = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            every.add(i);
        }
        double w = 0.0; // the minibatch fit
        double b = 0.0;
        double fullW = 0.0; // the full-batch fit
        double fullB = 0.0;
        plane.path("minibatch fit", line(plane, w, b), false, "tree");
        plane.path("full-batch fit", line(plane, fullW, fullB), false, "active");
        double startError = meanSquaredError(xs, ys, w, b);
        chart.add("minibatch", 0, startError);
        chart.add("full batch", 0, startError);
        int updates = 0;

        for (int epoch = 0; epoch < epochs; epoch++) {
            t.set("epoch", epoch + 1);
            double step = rate / (1.0 + decay * epoch); // the learning rate, shrinking each epoch if decay > 0
            t.set("rate", step);
            // A fresh random order each epoch; consecutive slices of it are the batches.
            List<Integer> order = new ArrayList<>(every);
            prng.shuffle(order);
            for (int first = 0; first < n; first += batchSize) {
                List<Integer> batch = new ArrayList<>(order.subList(first, Math.min(first + batchSize, n)));
                plane.markAll(batch, "frontier");
                double[] slope = gradient(xs, ys, batch, w, b);
                w -= step * slope[0];
                b -= step * slope[1];
                updates++;
                plane.path("minibatch fit", line(plane, w, b), false, "tree");
                chart.add("minibatch", epoch + (double) (first + batch.size()) / n, meanSquaredError(xs, ys, w, b));
                plane.markAll(batch, "idle");
            }
            t.set("minibatch updates", updates);

            // Full-batch descent takes one step per pass, on the exact slope.
            double[] slope = gradient(xs, ys, every, fullW, fullB);
            fullW -= step * slope[0];
            fullB -= step * slope[1];
            plane.path("full-batch fit", line(plane, fullW, fullB), false, "active");
            chart.add("full batch", epoch + 1, meanSquaredError(xs, ys, fullW, fullB));
        }

        t.set("w", w);
        t.set("b", b);
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Json> points = input.get("points").asList();
        double[] xs = new double[points.size()];
        double[] ys = new double[points.size()];
        for (int i = 0; i < points.size(); i++) {
            xs[i] = points.get(i).get(0).asDouble();
            ys[i] = points.get(i).get(1).asDouble();
        }
        for (int i = 0; i < xs.length; i++) {
            plane.add(xs[i], ys[i]);
        }
        t.legend("frontier", "In this batch");
        t.legend("tree", "Minibatch fit");
        t.legend("active", "Full-batch fit");
        TracedPlot chart = t.plot("error", List.of("minibatch", "full batch"), "epoch", "mean squared error");
        train(plane, chart, t, xs, ys, input.get("rate").asDouble(), input.get("decay").asDouble(),
                input.get("batch_size").asInt(), input.get("epochs").asInt(), new Prng(input.get("seed").asLong()));
    }
}
