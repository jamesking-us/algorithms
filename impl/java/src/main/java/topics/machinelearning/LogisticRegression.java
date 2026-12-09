// Logistic regression: learn a line between two classes, and how sure to be, by gradient descent on log loss.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.List;

public final class LogisticRegression {
    private LogisticRegression() {}

    /** The learned line w1·x + w2·y + b = 0: the probability of class 1 is one half on it. */
    public record Weights(double w1, double w2, double b) {}

    /** The average of -log(probability the model gave to the right class). */
    public static double logLoss(double[] xs, double[] ys, int[] labels, double w1, double w2, double b) {
        double total = 0.0;
        for (int i = 0; i < xs.length; i++) {
            double z = w1 * xs[i] + w2 * ys[i] + b;
            double margin = labels[i] == 1 ? z : -z;
            // -log(sigmoid(margin)), written so that a confident wrong answer cannot ask for log(0).
            total += Fmath.log(1.0 + Fmath.exp(-margin));
        }
        return total / xs.length;
    }

    /** How many points are on the wrong side of the line where the probability is one half. */
    public static int mistakes(double[] xs, double[] ys, int[] labels, double w1, double w2, double b) {
        int wrong = 0;
        for (int i = 0; i < xs.length; i++) {
            int predicted = w1 * xs[i] + w2 * ys[i] + b > 0.0 ? 1 : 0;
            if (predicted != labels[i]) {
                wrong++;
            }
        }
        return wrong;
    }

    /** Two points on the line w1·x + w2·y + b = 0, on opposite edges of the plane. None if there is no line. */
    private static List<double[]> boundary(TracedPlane plane, double w1, double w2, double b) {
        if (w1 == 0.0 && w2 == 0.0) {
            return List.of();
        }
        if (Math.abs(w2) >= Math.abs(w1)) { // closer to horizontal: one end on the left edge, one on the right
            return List.of(
                    new double[] {plane.xMin(), -(w1 * plane.xMin() + b) / w2},
                    new double[] {plane.xMax(), -(w1 * plane.xMax() + b) / w2});
        }
        return List.of(
                new double[] {-(w2 * plane.yMin() + b) / w1, plane.yMin()},
                new double[] {-(w2 * plane.yMax() + b) / w1, plane.yMax()});
    }

    /** Start with no line and take one step downhill on the loss per epoch. Return w1, w2 and b. */
    public static Weights logisticRegression(TracedPlane plane, TracedPlot chart, Tracer t, double[] xs, double[] ys,
            int[] labels, double rate, int epochs) {
        double w1 = 0.0;
        double w2 = 0.0;
        double b = 0.0;
        int wrong = mistakes(xs, ys, labels, w1, w2, b);
        t.set("mistakes", wrong);
        chart.add("loss", 0, logLoss(xs, ys, labels, w1, w2, b));
        for (int epoch = 1; epoch <= epochs; epoch++) {
            // The slope of the loss: each point pulls in proportion to how wrong its probability is.
            double slope1 = 0.0;
            double slope2 = 0.0;
            double slopeB = 0.0;
            for (int i = 0; i < xs.length; i++) {
                double error = Fmath.sigmoid(w1 * xs[i] + w2 * ys[i] + b) - labels[i];
                slope1 += error * xs[i];
                slope2 += error * ys[i];
                slopeB += error;
            }
            w1 -= rate * slope1 / xs.length;
            w2 -= rate * slope2 / xs.length;
            b -= rate * slopeB / xs.length;
            plane.path("boundary", boundary(plane, w1, w2, b), false, null);
            int stillWrong = mistakes(xs, ys, labels, w1, w2, b);
            if (stillWrong != wrong) {
                wrong = stillWrong;
                t.set("mistakes", wrong);
            }
            chart.add("loss", epoch, logLoss(xs, ys, labels, w1, w2, b));
        }
        return new Weights(w1, w2, b);
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Json> items = input.get("points").asList();
        double[] xs = new double[items.size()];
        double[] ys = new double[items.size()];
        int[] labels = new int[items.size()];
        for (int i = 0; i < xs.length; i++) {
            Json item = items.get(i);
            int point = plane.add(item.get(0).asDouble(), item.get(1).asDouble());
            plane.group(point, item.get(2).asInt());
            xs[i] = item.get(0).asDouble();
            ys[i] = item.get(1).asDouble();
            labels[i] = item.get(2).asInt();
        }
        TracedPlot chart = t.plot("loss", List.of("loss"), "epoch", "log loss");
        logisticRegression(plane, chart, t, xs, ys, labels, input.get("learning_rate").asDouble(),
                input.get("epochs").asInt());
    }
}
