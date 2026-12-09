// Gaussian mixture by expectation-maximisation: share each point among bell curves, then refit each curve to its share.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class GaussianMixtureEm {
    private GaussianMixtureEm() {}

    // The colour of group k on the plane is the colour of state COLOURS[k], so a curve can match its points.
    private static final String[] COLOURS = {"tree", "active", "done", "pivot"};
    private static final int SAMPLES = 51;

    private static final double LOG_TWO_PI = Fmath.log(2.0 * Fmath.PI);

    /** A weighted sum of one-dimensional normal distributions. */
    public static final class Mixture {
        final double[] means;
        final double[] variances;
        final double[] weights;

        Mixture(double[] means, double[] variances, double[] weights) {
            this.means = means;
            this.variances = variances;
            this.weights = weights;
        }

        int count() {
            return means.length;
        }

        /** log(weight_k · N(x | mean_k, variance_k)): the log of component k's share of the density at x. */
        double logPart(int k, double x) {
            double gap = x - means[k];
            return Fmath.log(weights[k]) - 0.5 * LOG_TWO_PI - 0.5 * Fmath.log(variances[k]) - gap * gap / (2.0 * variances[k]);
        }

        double part(int k, double x) {
            return Fmath.exp(logPart(k, x));
        }
    }

    /** The responsibilities of the E step and the log-likelihood of the data. */
    public record Shares(double[][] resp, double logLikelihood) {}

    /** Component k's weighted density, sampled across the plane. With k = -1, the whole mixture. */
    private static List<double[]> curve(TracedPlane plane, Mixture mixture, int k) {
        List<double[]> line = new ArrayList<>();
        for (int s = 0; s < SAMPLES; s++) {
            double x = plane.xMin() + (plane.xMax() - plane.xMin()) * s / (SAMPLES - 1);
            double y = 0.0;
            if (k >= 0) {
                y = mixture.part(k, x);
            } else {
                for (int j = 0; j < mixture.count(); j++) {
                    y += mixture.part(j, x);
                }
            }
            line.add(new double[] {x, y});
        }
        return line;
    }

    /**
     * E step: each component's responsibility for each point, and the log-likelihood of the data.
     *
     * <p>The responsibility of component k for point i is its share of the density at x_i. The
     * shares are worked out from logarithms, shifted by the largest, so that none underflows.
     */
    public static Shares expectation(double[] xs, Mixture mixture, TracedGrid shares) {
        int count = mixture.count();
        double[][] resp = new double[count][xs.length];
        double logLikelihood = 0.0;
        for (int i = 0; i < xs.length; i++) {
            double[] logs = new double[count];
            double top = 0.0;
            for (int k = 0; k < count; k++) {
                logs[k] = mixture.logPart(k, xs[i]);
                if (k == 0 || logs[k] > top) {
                    top = logs[k];
                }
            }
            double total = 0.0;
            for (int k = 0; k < count; k++) {
                resp[k][i] = Fmath.exp(logs[k] - top);
                total += resp[k][i];
            }
            for (int k = 0; k < count; k++) {
                resp[k][i] /= total;
                shares.setReal(k, i, resp[k][i]);
            }
            logLikelihood += top + Fmath.log(total);
        }
        return new Shares(resp, logLikelihood);
    }

    /** M step: refit every component to the points, each point counted by the component's responsibility for it. */
    public static void maximisation(double[] xs, double[][] resp, Mixture mixture, double floor) {
        for (int k = 0; k < mixture.count(); k++) {
            double amount = 0.0;
            double weightedSum = 0.0;
            for (int i = 0; i < xs.length; i++) {
                amount += resp[k][i];
                weightedSum += resp[k][i] * xs[i];
            }
            if (amount < 1e-12) {
                continue; // a component that explains nothing keeps its old parameters
            }
            double mean = weightedSum / amount;
            double spread = 0.0;
            for (int i = 0; i < xs.length; i++) {
                double gap = xs[i] - mean;
                spread += resp[k][i] * gap * gap;
            }
            mixture.means[k] = mean;
            // A component that shrinks onto one point would have zero variance and infinite density.
            mixture.variances[k] = Math.max(spread / amount, floor);
            mixture.weights[k] = amount / xs.length;
        }
    }

    /**
     * Alternate the two steps until the log-likelihood stops rising. Return the last log-likelihood.
     *
     * <p>The first {@code detailed} iterations show every responsibility; after that only the curves and
     * the parameters are shown, and the responsibilities once more at the end.
     */
    public static double em(TracedPlane plane, TracedGrid shares, TracedGrid parameters, TracedPlot chart, Tracer t,
            List<Integer> points, Mixture mixture, double floor, int iterations, double tolerance, int detailed) {
        double[] xs = new double[points.size()];
        for (int i = 0; i < xs.length; i++) {
            xs[i] = plane.x(points.get(i));
        }
        int count = mixture.count();
        List<Integer> centres = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            plane.path("component " + (k + 1), curve(plane, mixture, k), false, COLOURS[k]);
            centres.add(plane.add(mixture.means[k], mixture.part(k, mixture.means[k]), "mean " + (k + 1), "diamond"));
            plane.group(centres.get(k), k);
        }
        plane.path("mixture", curve(plane, mixture, -1), false, "frontier");
        int[] owner = new int[xs.length];
        Arrays.fill(owner, -1);
        double previous = 0.0;
        double logLikelihood = 0.0;
        double[][] resp = new double[0][0];
        boolean skipped = false;
        for (int iteration = 1; iteration <= iterations; iteration++) {
            t.set("iteration", iteration);
            if (iteration == detailed + 1) {
                t.note("Skipping ahead: from here on the responsibilities are worked out without being shown");
            }
            if (iteration > detailed) {
                skipped = true;
                t.pause();
            }
            Shares step = expectation(xs, mixture, shares);
            t.resume();
            resp = step.resp();
            logLikelihood = step.logLikelihood();
            // Colour each point by the component most responsible for it.
            for (int i = 0; i < xs.length; i++) {
                int best = 0;
                for (int k = 1; k < count; k++) {
                    if (resp[k][i] > resp[best][i]) {
                        best = k;
                    }
                }
                if (best != owner[i]) {
                    owner[i] = best;
                    plane.group(points.get(i), best);
                }
            }
            chart.add("log-likelihood", iteration - 1, logLikelihood);
            if (iteration > 1 && logLikelihood - previous < tolerance) {
                t.note("The log-likelihood rose by less than the tolerance: converged");
                break;
            }
            previous = logLikelihood;

            maximisation(xs, resp, mixture, floor);
            for (int k = 0; k < count; k++) {
                parameters.setReal(0, k, mixture.means[k]);
                parameters.setReal(1, k, mixture.variances[k]);
                parameters.setReal(2, k, mixture.weights[k]);
                plane.path("component " + (k + 1), curve(plane, mixture, k), false, COLOURS[k]);
                plane.move(centres.get(k), mixture.means[k], mixture.part(k, mixture.means[k]));
            }
            plane.path("mixture", curve(plane, mixture, -1), false, "frontier");
        }
        if (skipped) {
            for (int i = 0; i < xs.length; i++) {
                for (int k = 0; k < count; k++) {
                    shares.setReal(k, i, resp[k][i]);
                }
            }
        }
        return logLikelihood;
    }

    public static void run(Json input, Tracer t) {
        List<Json> given = input.get("means").asList();
        int count = given.size();
        double[] means = new double[count];
        for (int k = 0; k < count; k++) {
            means[k] = given.get(k).asDouble();
            t.legend(COLOURS[k], "Component " + (k + 1));
        }
        t.legend("frontier", "Mixture");
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        List<String> columns = new ArrayList<>();
        for (Json x : input.get("points").asList()) {
            points.add(plane.add(x.asDouble(), 0.0));
            columns.add(Integer.toString(points.size()));
        }
        List<String> names = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            names.add(Integer.toString(k + 1));
        }
        TracedGrid shares = t.table("responsibility", names, columns);
        TracedGrid parameters = t.table("parameters", List.of("mean", "variance", "weight"), names);
        double[] variances = new double[count];
        double[] weights = new double[count];
        Arrays.fill(variances, input.get("variance").asDouble());
        Arrays.fill(weights, 1.0 / count);
        Mixture mixture = new Mixture(means, variances, weights);
        for (int k = 0; k < count; k++) {
            parameters.setReal(0, k, mixture.means[k]);
            parameters.setReal(1, k, mixture.variances[k]);
            parameters.setReal(2, k, mixture.weights[k]);
        }
        TracedPlot chart = t.plot("likelihood", List.of("log-likelihood"), "iteration", "log-likelihood");
        em(plane, shares, parameters, chart, t, points, mixture, input.get("min_variance").asDouble(),
                input.get("iterations").asInt(), input.get("tolerance").asDouble(), input.get("detailed").asInt());
    }
}
