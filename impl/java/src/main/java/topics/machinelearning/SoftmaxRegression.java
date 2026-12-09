// Softmax regression: one linear score per class, turned into probabilities, trained by gradient descent on cross-entropy.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SoftmaxRegression {
    private SoftmaxRegression() {}

    // The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
    private static final String[] COLOURS = {"tree", "active", "done", "pivot"};

    /** Each class's score w_x·x + w_y·y + b at a position. Each row of weights is w_x, w_y, b. */
    public static double[] scores(double[][] weights, double x, double y) {
        double[] z = new double[weights.length];
        for (int k = 0; k < weights.length; k++) {
            z[k] = weights[k][0] * x + weights[k][1] * y + weights[k][2];
        }
        return z;
    }

    private static double largest(double[] values) {
        double top = values[0];
        for (double value : values) {
            if (value > top) {
                top = value;
            }
        }
        return top;
    }

    /** The softmax of the scores, shifted by the largest score so that no exponential overflows. */
    public static double[] probabilities(double[][] weights, double x, double y) {
        double[] z = scores(weights, x, y);
        double top = largest(z);
        double[] p = new double[z.length];
        for (int k = 0; k < z.length; k++) {
            p[k] = Fmath.exp(z[k] - top);
        }
        double total = 0.0;
        for (double value : p) {
            total += value;
        }
        for (int k = 0; k < p.length; k++) {
            p[k] /= total;
        }
        return p;
    }

    /** The average of -log(probability given to the right class). */
    public static double crossEntropy(double[][] weights, List<Double> xs, List<Double> ys, List<Integer> labels) {
        double total = 0.0;
        for (int i = 0; i < xs.size(); i++) {
            double[] z = scores(weights, xs.get(i), ys.get(i));
            double top = largest(z);
            double spread = 0.0;
            for (double score : z) {
                spread += Fmath.exp(score - top);
            }
            // -log softmax, written as log-sum-exp minus the right score, so that it never asks for log(0).
            total += top + Fmath.log(spread) - z[labels.get(i)];
        }
        return total / xs.size();
    }

    /** The class with the highest score; the earliest of several equal. */
    public static int predict(double[][] weights, double x, double y) {
        double[] z = scores(weights, x, y);
        int best = 0;
        for (int k = 1; k < z.length; k++) {
            if (z[k] > z[best]) {
                best = k;
            }
        }
        return best;
    }

    /** The part of a convex polygon where a·x + b·y + c &gt;= 0 (one step of Sutherland-Hodgman). */
    private static List<double[]> clip(List<double[]> polygon, double a, double b, double c) {
        List<double[]> kept = new ArrayList<>();
        for (int k = 0; k < polygon.size(); k++) {
            double[] p = polygon.get(k);
            double[] q = polygon.get((k + 1) % polygon.size());
            double pSide = a * p[0] + b * p[1] + c;
            double qSide = a * q[0] + b * q[1] + c;
            if (pSide >= 0.0) {
                kept.add(p);
            }
            if ((pSide >= 0.0) != (qSide >= 0.0)) {
                double share = pSide / (pSide - qSide);
                kept.add(new double[] {p[0] + share * (q[0] - p[0]), p[1] + share * (q[1] - p[1])});
            }
        }
        return kept;
    }

    /** Where class k scores at least as high as every other class: the plane cut by one line per rival. */
    public static List<double[]> region(TracedPlane plane, double[][] weights, int k) {
        List<double[]> polygon = List.of(
                new double[] {plane.xMin(), plane.yMin()}, new double[] {plane.xMax(), plane.yMin()},
                new double[] {plane.xMax(), plane.yMax()}, new double[] {plane.xMin(), plane.yMax()});
        for (int j = 0; j < weights.length; j++) {
            if (j != k && !polygon.isEmpty()) {
                polygon = clip(polygon, weights[k][0] - weights[j][0], weights[k][1] - weights[j][1],
                        weights[k][2] - weights[j][2]);
            }
        }
        return polygon.size() >= 3 ? polygon : List.of();
    }

    /** Start with every score zero and take one step downhill per epoch. Return the weights, one row per class. */
    public static double[][] softmaxRegression(TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t,
            List<Double> xs, List<Double> ys, List<Integer> labels, int classes, double rate, int epochs, int every) {
        int n = xs.size();
        double[][] weights = new double[classes][3];
        for (int epoch = 1; epoch <= epochs; epoch++) {
            chart.add("loss", epoch - 1, crossEntropy(weights, xs, ys, labels));
            // The slope for class k: each point pulls by (probability of k) - (1 if k is its class else 0).
            double[][] slopes = new double[classes][3];
            for (int i = 0; i < n; i++) {
                double[] p = probabilities(weights, xs.get(i), ys.get(i));
                for (int k = 0; k < classes; k++) {
                    double error = p[k] - (labels.get(i) == k ? 1.0 : 0.0);
                    slopes[k][0] += error * xs.get(i);
                    slopes[k][1] += error * ys.get(i);
                    slopes[k][2] += error;
                }
            }
            for (int k = 0; k < classes; k++) {
                for (int m = 0; m < 3; m++) {
                    weights[k][m] -= rate * slopes[k][m] / n;
                }
            }

            if (epoch % every == 0 || epoch == epochs) {
                t.set("epoch", epoch);
                for (int k = 0; k < classes; k++) {
                    for (int m = 0; m < 3; m++) {
                        table.setReal(k, m, weights[k][m]);
                    }
                    plane.path("class " + (k + 1), region(plane, weights, k), true, COLOURS[k]);
                }
                int wrong = 0;
                for (int i = 0; i < n; i++) {
                    if (predict(weights, xs.get(i), ys.get(i)) != labels.get(i)) {
                        wrong++;
                    }
                }
                t.set("mistakes", wrong);
            }
        }
        chart.add("loss", epochs, crossEntropy(weights, xs, ys, labels));
        return weights;
    }

    public static void run(Json input, Tracer t) {
        int classes = 0;
        for (Json item : input.get("points").asList()) {
            classes = Math.max(classes, item.get(2).asInt() + 1);
        }
        for (int k = 0; k < classes; k++) {
            t.legend(COLOURS[k], "Class " + (k + 1));
        }
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Double> xs = new ArrayList<>();
        List<Double> ys = new ArrayList<>();
        List<Integer> labels = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            int label = item.get(2).asInt();
            int point = plane.add(item.get(0).asDouble(), item.get(1).asDouble());
            plane.group(point, label);
            xs.add(item.get(0).asDouble());
            ys.add(item.get(1).asDouble());
            labels.add(label);
        }
        List<String> names = new ArrayList<>();
        for (int k = 0; k < classes; k++) {
            names.add("class " + (k + 1));
        }
        TracedGrid table = t.table("weights", names, List.of("w_x", "w_y", "b"));
        TracedPlot chart = t.plot("loss", List.of("loss"), "epoch", "cross-entropy");
        softmaxRegression(plane, table, chart, t, xs, ys, labels, classes, input.get("learning_rate").asDouble(),
                input.get("epochs").asInt(), input.get("every").asInt());
    }
}
