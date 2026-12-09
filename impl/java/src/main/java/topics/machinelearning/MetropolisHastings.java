// Metropolis-Hastings: draw samples from a distribution known only up to a constant, by a random walk that accepts or rejects each step.
//
// From the current point x, propose a point x' a random step away. If the target density is higher there,
// move. If it is lower, move only with probability density(x') / density(x), and otherwise stay at x and count
// x again. The constant that would make the density integrate to 1 cancels in that ratio, so it is never
// needed. In the long run the walk spends time in each region in proportion to the density there, so a
// histogram of the points it visits takes the target's shape.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MetropolisHastings {
    private MetropolisHastings() {}

    /** The target, up to a constant: a sum of bell curves, each given as [centre, width, height]. */
    static double density(double[][] bumps, double x) {
        double total = 0.0;
        for (double[] bump : bumps) {
            double d = (x - bump[0]) / bump[1];
            total += bump[2] * Fmath.exp(-0.5 * d * d);
        }
        return total;
    }

    /** The histogram bar that x falls in, or -1 if it is off the chart. */
    private static int binOf(TracedPlane plane, int bins, double x) {
        if (x < plane.xMin() || x >= plane.xMax()) {
            return -1;
        }
        return Math.min((int) ((x - plane.xMin()) / (plane.xMax() - plane.xMin()) * bins), bins - 1);
    }

    /** Run the chain for {@code steps} steps. The first {@code shown} are drawn one by one, then a summary every {@code every} steps. */
    static void sample(double[][] bumps, TracedPlane plane, TracedArray histogram, TracedPlot chart, Tracer t,
            double start, double stepSize, int steps, int shown, int every, Prng prng) {
        int bins = histogram.size();
        int[] counts = new int[bins];
        double x = start;
        double p = density(bumps, x);
        int current = plane.add(x, p, "x", "diamond");
        int proposal = plane.add(x, p, "proposal", "dot");
        boolean flagged = false; // whether the proposal is drawn as rejected
        int accepted = 0;
        for (int k = 1; k <= steps; k++) {
            // Propose: a random step from a bell curve centred on x, as likely in one direction as the other.
            double candidate = x + prng.nextGaussian() * stepSize;
            double q = density(bumps, candidate);
            if (flagged) {
                plane.mark(proposal, "idle");
                flagged = false;
            }
            plane.move(proposal, candidate, q);
            // Accept if q >= p, and otherwise with probability q / p: written u * p < q, it needs no division.
            double u = prng.nextDouble();
            if (u * p < q) {
                x = candidate;
                p = q;
                accepted++;
                plane.move(current, x, p);
            } else {
                plane.mark(proposal, "rejected");
                flagged = true;
            }
            // Either way the chain is now at x, and x is counted once more.
            int b = binOf(plane, bins, x);
            if (b >= 0) {
                counts[b]++;
                if (k <= shown) {
                    histogram.set(b, counts[b]);
                }
            }
            if (k == shown) {
                plane.remove(proposal);
                t.note("From here on the chain runs unseen; the histogram is redrawn every few steps");
            }
            if (k >= shown && (k % every == 0 || k == shown || k == steps)) {
                t.resume();
                for (int i = 0; i < bins; i++) {
                    if (histogram.peek(i) != counts[i]) {
                        histogram.set(i, counts[i]);
                    }
                }
                if (k > shown) {
                    plane.move(current, x, p);
                }
                t.set("step", k);
                t.set("accepted %", accepted * 100 / k);
                chart.add("acceptance", k, (double) accepted / k);
            }
            if (k >= shown) {
                t.pause(); // the chain goes on, but its steps are no longer recorded
            }
        }
        t.resume();
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Rejected proposal");
        TracedPlane plane = t.plane("target", input.get("plane"));
        List<Json> bumpList = input.get("bumps").asList();
        double[][] bumps = new double[bumpList.size()][];
        for (int b = 0; b < bumps.length; b++) {
            Json bump = bumpList.get(b);
            bumps[b] = new double[] {bump.get(0).asDouble(), bump.get(1).asDouble(), bump.get(2).asDouble()};
        }
        // Draw the target density as a curve.
        List<double[]> curve = new ArrayList<>();
        for (int i = 0; i < 61; i++) {
            double x = plane.xMin() + (plane.xMax() - plane.xMin()) * i / 60;
            curve.add(new double[] {x, density(bumps, x)});
        }
        plane.path("density", curve, false, null);
        TracedArray histogram = t.array("histogram", new int[input.get("bins").asInt()]);
        TracedPlot chart = t.plot("acceptance", List.of("acceptance"), "step", "fraction accepted");
        sample(bumps, plane, histogram, chart, t, input.get("start").asDouble(), input.get("step_size").asDouble(),
                input.get("steps").asInt(), input.get("shown").asInt(), input.get("every").asInt(),
                new Prng(input.get("seed").asLong()));
    }
}
