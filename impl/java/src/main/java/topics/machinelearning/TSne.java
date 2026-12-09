// t-SNE: lay out high-dimensional points on a plane so that each point keeps roughly the same near neighbours.
//
// First, for every pair of points, an affinity p_ij says how strongly they are neighbours in the original
// space: a bell curve around each point, its width chosen so that every point has about `perplexity`
// effective neighbours. Then the points start at random on the plane, where the affinity q_ij is measured
// with a heavy-tailed curve, 1 / (1 + distance^2). Gradient descent moves the points to make q match p:
// pairs with p > q attract, pairs with p < q repel. The heavy tail lets far-apart clusters drift well apart.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TSne {
    private TSne() {}

    static double[][] squaredDistances(double[][] data) {
        int n = data.length;
        double[][] result = new double[n][n];
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                double total = 0.0;
                for (int d = 0; d < data[i].length; d++) {
                    double diff = data[i][d] - data[j][d];
                    total += diff * diff;
                }
                result[i][j] = total;
            }
        }
        return result;
    }

    /**
     * p_j|i proportional to exp(-beta * d_ij^2); the entropy of that distribution in nats goes in {@code entropy[0]}.
     * Distances are counted from the nearest neighbour's. That changes no probability, but the nearest term is
     * exp(0) = 1, so the sum cannot underflow to 0 however narrow the bell.
     */
    static double[] conditionalRow(double[] distances, int i, double beta, double[] entropy) {
        double nearest = -1.0;
        for (int j = 0; j < distances.length; j++) {
            if (j != i && (nearest < 0.0 || distances[j] < nearest)) {
                nearest = distances[j];
            }
        }
        double[] row = new double[distances.length];
        double total = 0.0;
        for (int j = 0; j < distances.length; j++) {
            double value = j == i ? 0.0 : Fmath.exp(-beta * (distances[j] - nearest));
            row[j] = value;
            total += value;
        }
        if (total == 0.0) {
            entropy[0] = 0.0; // a point with no neighbours at all
            return row;
        }
        double weighted = 0.0;
        for (int j = 0; j < distances.length; j++) {
            row[j] = row[j] / total;
            weighted += (distances[j] - nearest) * row[j];
        }
        entropy[0] = Fmath.log(total) + beta * weighted;
        return row;
    }

    /** Find, by bisection, the width (as beta = 1 / 2 sigma^2) that gives point i the wanted perplexity. */
    static double[] calibrate(double[] distances, int i, double perplexity) {
        double target = Fmath.log(perplexity); // perplexity 2^H in bits is e^H in nats
        double beta = 1.0;
        double low = 0.0;
        double high = -1.0; // no upper bound found yet
        double[] entropy = new double[1];
        double[] row = conditionalRow(distances, i, beta, entropy);
        for (int attempt = 0; attempt < 50; attempt++) {
            if (entropy[0] - target < 1e-5 && target - entropy[0] < 1e-5) {
                break;
            }
            if (entropy[0] > target) {
                low = beta; // too many neighbours: narrow the bell
                beta = high < 0.0 ? beta * 2.0 : (beta + high) / 2.0;
            } else {
                high = beta; // too few: widen it
                beta = (beta + low) / 2.0;
            }
            row = conditionalRow(distances, i, beta, entropy);
        }
        return row;
    }

    /** The symmetric affinities p_ij = (p_j|i + p_i|j) / 2n, which sum to 1 over all pairs. */
    static double[][] affinities(double[][] data, double perplexity, TracedGrid table) {
        int n = data.length;
        double[][] distances = squaredDistances(data);
        double[][] conditional = new double[n][];
        for (int i = 0; i < n; i++) {
            conditional[i] = calibrate(distances[i], i, perplexity);
        }
        double[][] p = new double[n][n];
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                p[i][j] = (conditional[i][j] + conditional[j][i]) / (2.0 * n);
                table.setReal(i, j, p[i][j]);
            }
        }
        return p;
    }

    /** The unnormalised 1 / (1 + d^2) for every pair on the plane; their sum goes in {@code total[0]}. */
    static double[][] lowAffinities(TracedPlane plane, List<Integer> points, double[] total) {
        int n = points.size();
        double[][] kernel = new double[n][n];
        total[0] = 0.0;
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                if (i != j) {
                    double dx = plane.x(points.get(i)) - plane.x(points.get(j));
                    double dy = plane.y(points.get(i)) - plane.y(points.get(j));
                    kernel[i][j] = 1.0 / (1.0 + dx * dx + dy * dy);
                    total[0] += kernel[i][j];
                }
            }
        }
        return kernel;
    }

    /** KL(P || Q) = sum of p_ij * log(p_ij / q_ij): what the layout loses about the neighbourhoods. */
    static double divergence(double[][] p, double[][] kernel, double total) {
        double result = 0.0;
        for (int i = 0; i < p.length; i++) {
            for (int j = 0; j < p.length; j++) {
                if (i != j && p[i][j] > 0.0) {
                    result += p[i][j] * Fmath.log(p[i][j] * total / kernel[i][j]);
                }
            }
        }
        return result;
    }

    /** One step of gradient descent with momentum. Returns the divergence before the step. */
    static double step(double[][] p, TracedPlane plane, List<Integer> points, double[][] velocity, double rate,
            double momentum, double exaggeration) {
        int n = points.size();
        double[] sum = new double[1];
        double[][] kernel = lowAffinities(plane, points, sum);
        double total = sum[0];
        double loss = divergence(p, kernel, total);
        double[][] gradients = new double[n][];
        for (int i = 0; i < n; i++) {
            double gx = 0.0;
            double gy = 0.0;
            for (int j = 0; j < n; j++) {
                if (i != j) {
                    // 4 (p_ij - q_ij) / (1 + d^2) along y_i - y_j: positive pulls i towards j.
                    double strength = 4.0 * (exaggeration * p[i][j] - kernel[i][j] / total) * kernel[i][j];
                    gx += strength * (plane.x(points.get(i)) - plane.x(points.get(j)));
                    gy += strength * (plane.y(points.get(i)) - plane.y(points.get(j)));
                }
            }
            gradients[i] = new double[] {gx, gy};
        }
        for (int i = 0; i < n; i++) {
            velocity[i][0] = momentum * velocity[i][0] - rate * gradients[i][0];
            velocity[i][1] = momentum * velocity[i][1] - rate * gradients[i][1];
            plane.move(points.get(i), plane.x(points.get(i)) + velocity[i][0], plane.y(points.get(i)) + velocity[i][1]);
        }
        return loss;
    }

    public static void run(Json input, Tracer t) {
        List<Json> rows = input.get("data").asList();
        int n = rows.size();
        double[][] data = new double[n][];
        for (int i = 0; i < n; i++) {
            List<Json> values = rows.get(i).asList();
            data[i] = new double[values.size()];
            for (int d = 0; d < values.size(); d++) {
                data[i][d] = values.get(d).asDouble();
            }
        }
        List<String> names = new ArrayList<>();
        for (Json name : input.get("names").asList()) {
            names.add(name.asString());
        }
        TracedGrid table = t.table("affinity", names, names);
        double[][] p = affinities(data, input.get("perplexity").asDouble(), table);

        TracedPlane plane = t.plane("layout", input.get("plane"));
        Prng prng = new Prng(input.get("seed").asLong());
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            double x = prng.nextGaussian() * 0.1;
            double y = prng.nextGaussian() * 0.1;
            int point = plane.add(x, y, names.get(i), "dot");
            plane.group(point, input.get("groups").get(i).asInt());
            points.add(point);
        }
        TracedPlot chart = t.plot("divergence", List.of("KL divergence"), "iteration", "KL(P || Q)");

        double[][] velocity = new double[n][2];
        int iterations = input.get("iterations").asInt();
        int every = input.get("every").asInt();
        int early = input.get("early").asInt();
        double rate = input.get("rate").asDouble();
        double momentum = input.get("momentum").asDouble();
        double exaggerated = input.get("exaggeration").asDouble();
        t.set("exaggeration", exaggerated);
        t.pause(); // the layout is redrawn only every few iterations
        for (int k = 1; k <= iterations; k++) {
            double exaggeration = k <= early ? exaggerated : 1.0;
            if (k == early + 1) {
                t.resume();
                t.set("exaggeration", 1.0);
                t.note("Early exaggeration ends: the affinities p are no longer multiplied");
                t.pause();
            }
            double loss = step(p, plane, points, velocity, rate, momentum, exaggeration);
            if (k % every == 0 || k == iterations) {
                t.resume();
                t.set("iteration", k);
                for (int i = 0; i < n; i++) {
                    plane.move(points.get(i), plane.x(points.get(i)), plane.y(points.get(i)));
                }
                chart.add("KL divergence", k, loss);
                t.pause();
            }
        }
        t.resume();
    }
}
