// Hamiltonian Monte Carlo: draw samples from a density by sliding across it like a frictionless puck.
//
// The density p(q) becomes a landscape of height U(q) = -log p(q). Each step gives the puck a random push (a momentum
// drawn from a normal distribution), follows its motion for L leapfrog steps of size eps, and accepts the end point
// with probability exp(H_start - H_end), where H = U(q) + |momentum|^2 / 2 is the total energy. Exact motion keeps H
// fixed, so almost every proposal is accepted however far it travels; the leapfrog's error decides the rest. A
// random-walk Metropolis-Hastings chain runs on the same density for comparison.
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

public final class HamiltonianMonteCarlo {
    private HamiltonianMonteCarlo() {}

    /** -log of an unnormalised density on the plane, and its gradient. */
    static final class Target {
        private final boolean banana;
        private final double rho;
        private final double bend;
        private final double width;

        Target(Json spec) {
            banana = spec.get("kind").asString().equals("banana");
            rho = banana ? 0.0 : spec.get("rho").asDouble();
            bend = banana ? spec.get("bend").asDouble() : 0.0;
            width = banana ? spec.get("width").asDouble() : 1.0;
        }

        /** U(x, y). A correlated normal: (x² - 2ρxy + y²) / (2(1 - ρ²)). A banana: x²/2 + (y - b(x² - 1))² / (2w²). */
        double energy(double x, double y) {
            if (banana) {
                double bent = y - bend * (x * x - 1.0);
                return x * x / 2.0 + bent * bent / (2.0 * width * width);
            }
            return (x * x - 2.0 * rho * x * y + y * y) / (2.0 * (1.0 - rho * rho));
        }

        double[] gradient(double x, double y) {
            if (banana) {
                double bent = (y - bend * (x * x - 1.0)) / (width * width);
                return new double[] {x - 2.0 * bend * x * bent, bent};
            }
            double scale = 1.0 - rho * rho;
            return new double[] {(x - rho * y) / scale, (y - rho * x) / scale};
        }

        double density(double x, double y) {
            return Fmath.exp(-energy(x, y));
        }
    }

    /** The positions a leapfrog run visited and the momentum it ended with. */
    record Slide(List<double[]> path, double px, double py) {}

    /**
     * A half step of momentum, then alternating full steps of position and momentum, then a last half step. Returns
     * the positions visited and the final momentum.
     */
    static Slide leapfrog(Target target, double x, double y, double px, double py, double eps, int steps) {
        List<double[]> path = new ArrayList<>();
        path.add(new double[] {x, y});
        double[] slope = target.gradient(x, y);
        px -= eps / 2.0 * slope[0];
        py -= eps / 2.0 * slope[1];
        for (int step = 0; step < steps; step++) {
            x += eps * px;
            y += eps * py;
            path.add(new double[] {x, y});
            slope = target.gradient(x, y);
            if (step < steps - 1) {
                px -= eps * slope[0];
                py -= eps * slope[1];
            }
        }
        px -= eps / 2.0 * slope[0];
        py -= eps / 2.0 * slope[1];
        return new Slide(path, px, py);
    }

    /** Accept with probability min(1, exp(logRatio)). A uniform number is drawn every time, accepted or not. */
    static boolean accepted(Prng prng, double logRatio) {
        double u = prng.nextDouble();
        return logRatio >= 0.0 || u < Fmath.exp(logRatio);
    }

    /** Newton's method for the square root: the same steps in every language. */
    static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double guess = x > 1.0 ? x : 1.0;
        for (int n = 0; n < 80; n++) {
            double better = 0.5 * (guess + x / guess);
            if (better >= guess) {
                break;
            }
            guess = better;
        }
        return guess;
    }

    /** The average distance from one sample to the next; a rejection counts as a jump of zero. */
    static double meanJump(List<Double> xs, List<Double> ys) {
        double total = 0.0;
        for (int k = 1; k < xs.size(); k++) {
            double dx = xs.get(k) - xs.get(k - 1);
            double dy = ys.get(k) - ys.get(k - 1);
            total += squareRoot(dx * dx + dy * dy);
        }
        return total / (xs.size() - 1);
    }

    /** The correlation between each sample's x and the next one's: near 1 means the chain barely moves. */
    static double lagOne(List<Double> values) {
        double mean = 0.0;
        for (double v : values) {
            mean += v;
        }
        mean /= values.size();
        double top = 0.0;
        double bottom = 0.0;
        for (int k = 0; k < values.size(); k++) {
            bottom += (values.get(k) - mean) * (values.get(k) - mean);
            if (k > 0) {
                top += (values.get(k) - mean) * (values.get(k - 1) - mean);
            }
        }
        return bottom > 0.0 ? top / bottom : 1.0;
    }

    /** A non-negative number as text with one decimal, the same in every language. */
    static String onePlace(double x) {
        int tenths = (int) (x * 10.0 + 0.5);
        return (tenths / 10) + "." + (tenths % 10);
    }

    private static double last(List<Double> values) {
        return values.get(values.size() - 1);
    }

    public static void run(Json input, Tracer t) {
        Prng prng = new Prng(input.get("seed").asLong());
        Target target = new Target(input.get("target"));
        double eps = input.get("eps").asDouble();
        int steps = input.get("steps").asInt();
        double walk = input.get("walk").asDouble();
        int samples = input.get("samples").asInt();
        t.legend("path", "Accepted trajectory");
        t.legend("rejected", "Rejected trajectory");

        TracedPlane plane = t.plane("target density", input.get("plane"));
        plane.setField(31, 31, target::density, false);
        TracedPlot chart = t.plot("x of each sample", List.of("HMC", "random walk"), "sample", "x");
        double startX = input.get("start").get(0).asDouble();
        double startY = input.get("start").get(1).asDouble();
        List<Double> hx = new ArrayList<>(List.of(startX));
        List<Double> hy = new ArrayList<>(List.of(startY));
        List<Double> wx = new ArrayList<>(List.of(startX));
        List<Double> wy = new ArrayList<>(List.of(startY));
        int first = plane.add(startX, startY);
        plane.group(first, 0);
        int hmcAccepted = 0;
        int walkAccepted = 0;
        double worst = 0.0;
        t.set("step size", eps);
        t.set("leapfrog steps", steps);
        for (int n = 1; n <= samples; n++) {
            // HMC: a random push, a simulated slide, then accept or reject the end of the slide.
            double x = last(hx);
            double y = last(hy);
            double px = prng.nextGaussian();
            double py = prng.nextGaussian();
            double start = target.energy(x, y) + (px * px + py * py) / 2.0;
            Slide slide = leapfrog(target, x, y, px, py, eps, steps);
            px = slide.px();
            py = slide.py();
            double[] end = slide.path().get(slide.path().size() - 1);
            double endX = end[0];
            double endY = end[1];
            double finish = target.energy(endX, endY) + (px * px + py * py) / 2.0;
            double error = finish - start;
            t.set("energy error", error);
            if ((error >= 0.0 ? error : -error) > (worst >= 0.0 ? worst : -worst)) {
                worst = error;
            }
            if (accepted(prng, start - finish)) {
                plane.path("trajectory", slide.path(), false, "path");
                int point = plane.add(endX, endY);
                plane.group(point, 0);
                hx.add(endX);
                hy.add(endY);
                hmcAccepted++;
            } else {
                plane.path("trajectory", slide.path(), false, "rejected");
                hx.add(x);
                hy.add(y);
            }
            chart.add("HMC", n, last(hx));

            // Random-walk Metropolis-Hastings: a small random step, kept with probability p(new) / p(old).
            x = last(wx);
            y = last(wy);
            double dx = prng.nextGaussian();
            double dy = prng.nextGaussian();
            double newX = x + walk * dx;
            double newY = y + walk * dy;
            if (accepted(prng, target.energy(x, y) - target.energy(newX, newY))) {
                int point = plane.add(newX, newY, null, "diamond");
                plane.group(point, 1);
                wx.add(newX);
                wy.add(newY);
                walkAccepted++;
            } else {
                wx.add(x);
                wy.add(y);
            }
            chart.add("random walk", n, last(wx));
        }

        TracedGrid table = t.table("chains", List.of("HMC", "random walk"),
                List.of("accepted %", "mean jump", "lag-1 correlation of x"));
        table.set(0, 0, 100 * hmcAccepted / samples);
        table.set(1, 0, 100 * walkAccepted / samples);
        double hmcJump = meanJump(hx, hy);
        double walkJump = meanJump(wx, wy);
        table.setReal(0, 1, hmcJump);
        table.setReal(1, 1, walkJump);
        table.setReal(0, 2, lagOne(hx));
        table.setReal(1, 2, lagOne(wx));
        t.set("largest energy error", worst);
        if (hmcAccepted * 2 < samples) {
            t.note("Only " + hmcAccepted + " of " + samples + " trajectories accepted: with steps this large the leapfrog"
                    + " does not keep the energy, the error grows, and exp(H_start - H_end) is tiny");
        } else if (walkJump == 0.0) {
            t.note("Every random-walk proposal was rejected: that chain never left its starting point");
        } else if (hmcJump > 2.0 * walkJump) {
            t.note("Each HMC sample costs " + steps + " gradient evaluations but moves on average "
                    + onePlace(hmcJump / walkJump) + " times as far as a random-walk step");
        } else {
            t.note("With L = " + steps + " the slide is too short to go anywhere: HMC moves barely further than the random"
                    + " walk, and its samples stay strongly correlated");
        }
    }
}
