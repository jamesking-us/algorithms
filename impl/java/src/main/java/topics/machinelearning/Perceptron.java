// Perceptron: learn a straight line that separates two classes by correcting one mistake at a time.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Perceptron {
    private Perceptron() {}

    /** The learned line w1·x + w2·y + b = 0, and whether an epoch passed without a mistake. */
    public record Weights(double w1, double w2, double b, boolean converged) {}

    /** Class 1 on the positive side of the line w1·x + w2·y + b = 0, class 0 otherwise. */
    public static int predict(double w1, double w2, double b, double x, double y) {
        return w1 * x + w2 * y + b > 0.0 ? 1 : 0;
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

    /** Return the weights w1, w2, b and whether an epoch passed without a mistake. */
    public static Weights perceptron(TracedPlane plane, TracedPlot chart, Tracer t, List<Integer> points,
            List<Integer> labels, int maxEpochs) {
        double w1 = 0.0;
        double w2 = 0.0;
        double b = 0.0;
        for (int epoch = 1; epoch <= maxEpochs; epoch++) {
            t.set("epoch", epoch);
            int mistakes = 0;
            for (int i = 0; i < points.size(); i++) {
                plane.probe(points.get(i));
                double x = plane.x(points.get(i));
                double y = plane.y(points.get(i));
                int error = labels.get(i) - predict(w1, w2, b, x, y);
                if (error != 0) {
                    // The update rule: add the point to the weights if it should be on the
                    // positive side, subtract it if it should be on the other.
                    mistakes++;
                    plane.mark(points.get(i), "active");
                    w1 += error * x;
                    w2 += error * y;
                    b += error;
                    plane.path("boundary", boundary(plane, w1, w2, b), false, null);
                    plane.mark(points.get(i), "idle");
                }
            }
            chart.add("mistakes", epoch, mistakes);
            if (mistakes == 0) {
                plane.path("boundary", boundary(plane, w1, w2, b), false, "path");
                return new Weights(w1, w2, b, true);
            }
        }
        t.note("Stopped at the limit of " + maxEpochs + " epochs: the last one still made mistakes");
        return new Weights(w1, w2, b, false);
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        List<Integer> labels = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            int label = item.get(2).asInt();
            int point = plane.add(item.get(0).asDouble(), item.get(1).asDouble());
            plane.group(point, label);
            points.add(point);
            labels.add(label);
        }
        TracedPlot chart = t.plot("mistakes", List.of("mistakes"), "epoch", "mistakes");
        perceptron(plane, chart, t, points, labels, input.get("max_epochs").asInt());
    }
}
