// Denoising diffusion: destroy a shape with noise a little at a time, then make new samples by undoing it.
//
// Forward, each step shrinks every point slightly and adds Gaussian noise, until the shape is a blob.
// Backward, generation starts from fresh noise and steps back; each step needs the score, the direction in
// which the noised data are more likely. A real model learns the score with a network. Here the data are a
// few known points, so the noised data are exactly a mixture of Gaussians and its score is computed in closed
// form: no network is trained.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class DiffusionModel {
    private DiffusionModel() {}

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

    /**
     * How much noise each step adds. beta[t] rises in a straight line; signal[t] is what is left of the data:
     * the product of (1 - beta) so far, usually written alpha-bar. Index 0 is the clean data.
     */
    static final class Schedule {
        final int steps;
        final double[] beta;
        final double[] signal;

        Schedule(int steps, double first, double last) {
            this.steps = steps;
            beta = new double[steps + 1];
            signal = new double[steps + 1];
            signal[0] = 1.0;
            for (int t = 1; t <= steps; t++) {
                double b = steps == 1 ? first : first + (last - first) * (t - 1) / (steps - 1);
                beta[t] = b;
                signal[t] = signal[t - 1] * (1.0 - b);
            }
        }
    }

    /** One forward step: keep sqrt(1 - beta) of the point and add noise of variance beta. */
    static double[] noiseStep(double x, double y, double beta, Prng prng) {
        double keep = squareRoot(1.0 - beta);
        double spread = squareRoot(beta);
        double noiseX = prng.nextGaussian();
        double noiseY = prng.nextGaussian();
        return new double[] {keep * x + spread * noiseX, keep * y + spread * noiseY};
    }

    /**
     * The exact score of the noised data at (x, y): the slope of the log of their density.
     * After noising, data point d is a Gaussian centred on sqrt(signal) * d with variance 1 - signal. The score
     * of that mixture points from (x, y) towards a weighted average of the centres, nearer ones weighing more.
     */
    static double[] score(double x, double y, double[][] data, double signal) {
        double scale = squareRoot(signal);
        double variance = 1.0 - signal;
        double[] exponents = new double[data.length];
        for (int k = 0; k < data.length; k++) {
            double dx = x - scale * data[k][0];
            double dy = y - scale * data[k][1];
            exponents[k] = -(dx * dx + dy * dy) / (2.0 * variance);
        }
        double top = exponents[0];
        for (double e : exponents) {
            top = Math.max(top, e);
        }
        double total = 0.0;
        double meanX = 0.0;
        double meanY = 0.0;
        for (int k = 0; k < data.length; k++) {
            double weight = Fmath.exp(exponents[k] - top);
            total += weight;
            meanX += weight * scale * data[k][0];
            meanY += weight * scale * data[k][1];
        }
        return new double[] {(meanX / total - x) / variance, (meanY / total - y) / variance};
    }

    /** One backward step from level t to t - 1: move along the score, undo the shrinking, add a little noise back. */
    static double[] denoiseStep(double x, double y, double[][] data, Schedule schedule, int t, Prng prng) {
        double beta = schedule.beta[t];
        double[] s = score(x, y, data, schedule.signal[t]);
        double grow = squareRoot(1.0 - beta);
        double meanX = (x + beta * s[0]) / grow;
        double meanY = (y + beta * s[1]) / grow;
        if (t == 1) {
            return new double[] {meanX, meanY}; // the last step adds no noise
        }
        double spread = squareRoot(beta);
        double noiseX = prng.nextGaussian();
        double noiseY = prng.nextGaussian();
        return new double[] {meanX + spread * noiseX, meanY + spread * noiseY};
    }

    /**
     * The mean squared distance from each point to the nearest data point, shrunk as that noise level shrinks it.
     * At level 0 this is the distance to the data themselves: 0 when every point sits on the shape.
     */
    static double distanceToData(double[][] cloud, double[][] data, double signal) {
        double scale = squareRoot(signal);
        double total = 0.0;
        for (double[] p : cloud) {
            double best = -1.0;
            for (double[] d : data) {
                double dx = p[0] - scale * d[0];
                double dy = p[1] - scale * d[1];
                double square = dx * dx + dy * dy;
                if (best < 0.0 || square < best) {
                    best = square;
                }
            }
            total += best;
        }
        return total / cloud.length;
    }

    private static void show(TracedPlane plane, List<Integer> points, double[][] cloud) {
        for (int i = 0; i < points.size(); i++) {
            plane.move(points.get(i), cloud[i][0], cloud[i][1]);
        }
    }

    public static void run(Json input, Tracer t) {
        List<Json> given = input.get("data").asList();
        double[][] data = new double[given.size()][];
        for (int k = 0; k < data.length; k++) {
            data[k] = new double[] {given.get(k).get(0).asDouble(), given.get(k).get(1).asDouble()};
        }
        int steps = input.get("steps").asInt();
        int every = input.get("every").asInt();
        Schedule schedule = new Schedule(steps, input.get("beta_first").asDouble(), input.get("beta_last").asDouble());
        Prng prng = new Prng(input.get("seed").asLong());
        t.legend("target", "Data");
        t.legend("active", "Sample");

        // Forward: the data themselves are noised, step by step.
        TracedPlane noising = t.plane("noising", input.get("plane"));
        TracedPlot chart = t.plot("distance", List.of("noising", "sampling"), "noise level",
                "squared distance to the nearest data point");
        double[][] cloud = new double[data.length][];
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < data.length; i++) {
            cloud[i] = data[i].clone();
            points.add(noising.add(cloud[i][0], cloud[i][1]));
        }
        noising.markAll(points, "target");
        t.set("noise level", 0);
        chart.add("noising", 0, 0.0);
        for (int level = 1; level <= steps; level++) {
            for (int i = 0; i < cloud.length; i++) {
                cloud[i] = noiseStep(cloud[i][0], cloud[i][1], schedule.beta[level], prng);
            }
            if (level % every == 0 || level == steps) {
                t.set("noise level", level);
                t.set("signal left", schedule.signal[level]);
                show(noising, points, cloud);
                chart.add("noising", level, distanceToData(cloud, data, schedule.signal[level]));
            }
        }
        t.note("The shape is gone: what is left is almost pure noise, whatever the data were");

        // Backward: start from fresh noise and step back with the score of the noised data.
        TracedPlane sampling = t.plane("sampling", input.get("plane"));
        List<Integer> shape = new ArrayList<>();
        for (double[] d : data) {
            shape.add(sampling.add(d[0], d[1], null, "diamond"));
        }
        sampling.markAll(shape, "target");
        int count = input.get("samples").asInt();
        double[][] drawn = new double[count][];
        for (int i = 0; i < count; i++) {
            double x = prng.nextGaussian();
            double y = prng.nextGaussian();
            drawn[i] = new double[] {x, y};
        }
        List<Integer> samples = new ArrayList<>();
        for (double[] p : drawn) {
            samples.add(sampling.add(p[0], p[1]));
        }
        sampling.markAll(samples, "active");
        t.set("noise level", steps);
        t.set("signal left", schedule.signal[steps]);
        chart.add("sampling", steps, distanceToData(drawn, data, schedule.signal[steps]));
        for (int level = steps; level >= 1; level--) {
            for (int i = 0; i < drawn.length; i++) {
                drawn[i] = denoiseStep(drawn[i][0], drawn[i][1], data, schedule, level, prng);
            }
            if ((level - 1) % every == 0) {
                t.set("noise level", level - 1);
                t.set("signal left", schedule.signal[level - 1]);
                show(sampling, samples, drawn);
                chart.add("sampling", level - 1, distanceToData(drawn, data, schedule.signal[level - 1]));
            }
        }
        double off = distanceToData(drawn, data, 1.0);
        t.set("distance to the data", off);
        if (off < 0.01) {
            t.note("Every sample has landed on the shape, at or right beside a data point: the exact score of a small data set can only give that data back");
        } else {
            t.note("The steps were too coarse: the samples stop short of the shape, between the data points");
        }
    }
}
