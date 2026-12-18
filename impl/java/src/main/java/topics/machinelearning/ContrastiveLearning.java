// Contrastive learning: pull the two views of each item together and push every other item away.
//
// Every view has an embedding, a point on the unit circle, and the similarity of two views is the dot
// product of their embeddings. For each view the loss is a softmax over all the other views, at a
// temperature, that wants the partner view to win (InfoNCE). Gradient descent moves the points along the
// circle. Here each embedding is its own free parameter; a real system trains a network that produces them.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ContrastiveLearning {
    private ContrastiveLearning() {}

    /** Newton's method for the square root, written out so every language rounds the same way. */
    static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double guess = x > 1.0 ? x : 1.0;
        for (int k = 0; k < 60; k++) {
            guess = 0.5 * (guess + x / guess);
        }
        return guess;
    }

    /** The unit vector in the direction of (x, y). */
    static double[] ontoCircle(double x, double y) {
        double length = squareRoot(x * x + y * y);
        return new double[] {x / length, y / length};
    }

    /** The dot product of two unit vectors: the cosine of the angle between them. */
    static double similarity(double[] a, double[] b) {
        return a[0] * b[0] + a[1] * b[1];
    }

    /** Views 2k and 2k+1 are the two views of item k. */
    static int partner(int view) {
        return view % 2 == 0 ? view + 1 : view - 1;
    }

    /** The softmax over every view but i itself of similarity / temperature: how hard i looks at each. */
    static double[] attention(double[][] u, int i, double temperature) {
        int n = u.length;
        double[] scores = new double[n];
        for (int k = 0; k < n; k++) {
            scores[k] = similarity(u[i], u[k]) / temperature;
        }
        double top = scores[partner(i)];
        for (int k = 0; k < n; k++) {
            if (k != i && scores[k] > top) {
                top = scores[k];
            }
        }
        double[] weights = new double[n];
        for (int k = 0; k < n; k++) {
            weights[k] = k == i ? 0.0 : Fmath.exp(scores[k] - top);
        }
        double total = 0.0;
        for (double w : weights) {
            total += w;
        }
        for (int k = 0; k < n; k++) {
            weights[k] = weights[k] / total;
        }
        return weights;
    }

    /** The mean over views of -log(share of the softmax the partner gets); without the push, just -similarity / T. */
    static double loss(double[][] u, double temperature, boolean push) {
        double total = 0.0;
        for (int i = 0; i < u.length; i++) {
            if (push) {
                total -= Fmath.log(attention(u, i, temperature)[partner(i)]);
            } else {
                total -= similarity(u[i], u[partner(i)]) / temperature;
            }
        }
        return total / u.length;
    }

    /**
     * The slope of the loss with respect to each embedding.
     * The loss of view i changes with the similarity s(i, k) at the rate (p(i, k) - [k is i's partner]) / T:
     * negative for the partner (raise that similarity), positive for everyone else (lower it).
     */
    static double[][] slopes(double[][] u, double temperature, boolean push) {
        int n = u.length;
        double[][] result = new double[n][2];
        for (int i = 0; i < n; i++) {
            double[] p = push ? attention(u, i, temperature) : new double[n];
            for (int k = 0; k < n; k++) {
                if (k == i) {
                    continue;
                }
                double rate = (p[k] - (k == partner(i) ? 1.0 : 0.0)) / (temperature * n);
                // s(i, k) = u[i] . u[k] depends on both ends.
                result[i][0] += rate * u[k][0];
                result[i][1] += rate * u[k][1];
                result[k][0] += rate * u[i][0];
                result[k][1] += rate * u[i][1];
            }
        }
        return result;
    }

    /** One step of gradient descent, then every embedding is put back on the circle. */
    static void step(double[][] u, double temperature, boolean push, double rate) {
        double[][] g = slopes(u, temperature, push);
        for (int i = 0; i < u.length; i++) {
            u[i] = ontoCircle(u[i][0] - rate * g[i][0], u[i][1] - rate * g[i][1]);
        }
    }

    /** The mean similarity of a view and its partner: 1 when every pair has met. */
    static double ownPair(double[][] u) {
        double total = 0.0;
        for (int i = 0; i < u.length; i++) {
            total += similarity(u[i], u[partner(i)]);
        }
        return total / u.length;
    }

    /** The mean, over views, of the similarity to the closest view of a different item. */
    static double nearestOther(double[][] u) {
        double total = 0.0;
        for (int i = 0; i < u.length; i++) {
            double best = -1.0;
            for (int k = 0; k < u.length; k++) {
                if (k != i && k != partner(i)) {
                    best = Math.max(best, similarity(u[i], u[k]));
                }
            }
            total += best;
        }
        return total / u.length;
    }

    /** Points around the unit circle, for the picture only. */
    private static List<double[]> circle(int segments) {
        List<double[]> points = new ArrayList<>();
        for (int k = 0; k < segments; k++) {
            double angle = 2.0 * Fmath.PI * k / segments;
            double x = Fmath.cos(angle);
            double y = Fmath.sin(angle);
            points.add(new double[] {x, y});
        }
        return points;
    }

    public static void run(Json input, Tracer t) {
        List<String> names = new ArrayList<>();
        for (Json name : input.get("items").asList()) {
            names.add(name.asString());
        }
        double temperature = input.get("temperature").asDouble();
        boolean push = input.get("push").asBoolean();
        double startSpread = input.get("start_spread").asDouble();
        double rate = input.get("rate").asDouble();
        Prng prng = new Prng(input.get("seed").asLong());
        // An untrained start: every embedding is the same direction plus a little noise.
        double[][] u = new double[2 * names.size()][];
        for (int i = 0; i < u.length; i++) {
            double dx = prng.nextGaussian() * startSpread;
            double dy = prng.nextGaussian() * startSpread;
            u[i] = ontoCircle(1.0 + dx, dy);
        }

        TracedPlane plane = t.plane("embeddings", input.get("plane"));
        plane.path("unit circle", circle(48), true, null);
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < u.length; i++) {
            int point = plane.add(u[i][0], u[i][1], names.get(i / 2) + (i % 2 + 1), "dot");
            plane.group(point, i / 2);
            points.add(point);
        }
        TracedPlot chart = t.plot("similarity", List.of("own pair", "nearest other item"), "epoch", "similarity");
        TracedPlot lossChart = t.plot("loss", List.of("loss"), "epoch", "loss");
        t.set("temperature", temperature);
        t.set("epoch", 0);
        chart.add("own pair", 0, ownPair(u));
        chart.add("nearest other item", 0, nearestOther(u));
        lossChart.add("loss", 0, loss(u, temperature, push));
        if (!push) {
            t.note("The push-apart term is switched off: only the pull between the two views of an item is left");
        }

        int epochs = input.get("epochs").asInt();
        int every = input.get("every").asInt();
        for (int epoch = 1; epoch <= epochs; epoch++) {
            step(u, temperature, push, rate);
            if (epoch % every == 0 || epoch == epochs) {
                t.set("epoch", epoch);
                for (int i = 0; i < u.length; i++) {
                    plane.move(points.get(i), u[i][0], u[i][1]);
                }
                chart.add("own pair", epoch, ownPair(u));
                chart.add("nearest other item", epoch, nearestOther(u));
                lossChart.add("loss", epoch, loss(u, temperature, push));
            }
        }

        double pair = ownPair(u);
        double other = nearestOther(u);
        t.set("own pair", pair);
        t.set("nearest other item", other);
        // With the items spread evenly round the circle, neighbours would be this similar and no more.
        double even = Fmath.cos(2.0 * Fmath.PI / names.size());
        if (other > 0.9) {
            t.note("Other items are as close as the partner: the embedding cannot tell items apart");
        } else if (pair > 0.9 && other > even + 0.15) {
            t.note("Each pair has met, but the items are still crowded together, not spread evenly round the circle: the push apart has been weak");
        } else if (pair > 0.9) {
            t.note("Each pair has met and the items stand apart: similarity now means same item");
        } else {
            t.note("The pairs have not met yet");
        }
    }
}
