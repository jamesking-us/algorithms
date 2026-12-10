// BFGS: a quasi-Newton method that learns the curvature of the function from its own steps.
//
// Keep a matrix H that stands in for the inverse of the Hessian, starting from the identity.
// Each iteration steps along p = −H·g with a backtracking line search, and then corrects H so
// that it maps the change in gradient y back to the step s just taken (H·y = s). No second
// derivative is ever computed, yet near the minimum the steps become Newton steps.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.List;

public final class Bfgs {
    private Bfgs() {}

    private static final double LN10 = 2.302585092994046;
    /** The share of the predicted drop a step must achieve. */
    private static final double ARMIJO = 1e-4;
    private static final int MAX_HALVINGS = 40;

    /**
     * f = (x − 1)² + valley·(y − bend·x²)². With bend 1 and valley 100 it is Rosenbrock's banana;
     * with bend 0 a stretched bowl.
     */
    public record Surface(double valley, double bend) {}

    /** The function to minimise. Its minimum is 0, at (1, bend). */
    public static double value(Surface s, double x, double y) {
        double r = y - s.bend() * x * x;
        return (x - 1.0) * (x - 1.0) + s.valley() * r * r;
    }

    public static double[] gradient(Surface s, double x, double y) {
        double r = y - s.bend() * x * x;
        return new double[] {2.0 * (x - 1.0) - 4.0 * s.valley() * s.bend() * x * r, 2.0 * s.valley() * r};
    }

    /** Halve the step length from 1 until f drops by at least a small share of what the slope promises. */
    private static double lineSearch(Surface s, double[] x, double[] g, double[] p) {
        double here = value(s, x[0], x[1]);
        double slope = g[0] * p[0] + g[1] * p[1]; // negative along a downhill direction
        double alpha = 1.0;
        for (int k = 0; k < MAX_HALVINGS; k++) {
            if (value(s, x[0] + alpha * p[0], x[1] + alpha * p[1]) <= here + ARMIJO * alpha * slope) {
                break;
            }
            alpha = alpha / 2.0;
        }
        return alpha;
    }

    /** log₁₀ of the length of the gradient, from its square. */
    private static double slopeDigits(double[] g) {
        double gg = Math.max(g[0] * g[0] + g[1] * g[1], 1e-32);
        return Fmath.log(gg) / (2.0 * LN10);
    }

    /**
     * The BFGS update of the inverse Hessian, in place: H ← (I − ρ·s·yᵀ)·H·(I − ρ·y·sᵀ) + ρ·s·sᵀ, ρ = 1 / (yᵀs).
     *
     * <p>Written out for a symmetric H with v = H·y, this is
     * H ← H + (yᵀs + yᵀv)·s·sᵀ / (yᵀs)² − (v·sᵀ + s·vᵀ) / (yᵀs).
     * It is skipped, returning false, when yᵀs is not positive: the update would spoil H.
     */
    public static boolean update(double[][] h, double[] s, double[] y) {
        double sy = s[0] * y[0] + s[1] * y[1];
        if (sy <= 0.0) {
            return false;
        }
        double[] v = {h[0][0] * y[0] + h[0][1] * y[1], h[1][0] * y[0] + h[1][1] * y[1]};
        double yv = y[0] * v[0] + y[1] * v[1];
        double grow = (sy + yv) / (sy * sy);
        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 2; j++) {
                h[i][j] = h[i][j] + grow * s[i] * s[j] - (v[i] * s[j] + s[i] * v[j]) / sy;
            }
        }
        return true;
    }

    private static void showH(TracedGrid table, double[][] h) {
        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 2; j++) {
                table.setReal(i, j, h[i][j]);
            }
        }
    }

    /** BFGS and steepest descent (with the same line search) from one start, a step each in turn. */
    public static double[] race(TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t, Surface s,
            double[] start, double tolerance, int maxSteps) {
        double limit = tolerance * tolerance;
        double[] x = {start[0], start[1]};
        double[] g = gradient(s, x[0], x[1]);
        double[][] h = {{1.0, 0.0}, {0.0, 1.0}};
        int bfgs = plane.add(x[0], x[1], "BFGS", "dot");
        plane.path("BFGS trail", List.of(new double[] {x[0], x[1]}), false, "path");
        chart.add("BFGS", 0, slopeDigits(g));
        showH(table, h);

        double[] sd = {start[0], start[1]};
        double[] sdG = {g[0], g[1]};
        int descent = plane.add(sd[0], sd[1], "steepest descent", "dot");
        plane.path("descent trail", List.of(new double[] {sd[0], sd[1]}), false, "visited");
        chart.add("steepest descent", 0, slopeDigits(sdG));

        boolean bfgsRunning = g[0] * g[0] + g[1] * g[1] >= limit;
        boolean descentRunning = bfgsRunning;
        for (int step = 1; step <= maxSteps; step++) {
            if (!bfgsRunning && !descentRunning) {
                break;
            }
            if (bfgsRunning) {
                double[] p = {-(h[0][0] * g[0] + h[0][1] * g[1]), -(h[1][0] * g[0] + h[1][1] * g[1])};
                double alpha = lineSearch(s, x, g, p);
                double[] stepS = {alpha * p[0], alpha * p[1]};
                x = new double[] {x[0] + stepS[0], x[1] + stepS[1]};
                double[] newG = gradient(s, x[0], x[1]);
                double[] changeY = {newG[0] - g[0], newG[1] - g[1]};
                g = newG;
                plane.move(bfgs, x[0], x[1]);
                plane.extend("BFGS trail", x[0], x[1]);
                table.setReal(2, 0, stepS[0]);
                table.setReal(2, 1, stepS[1]);
                table.setReal(3, 0, changeY[0]);
                table.setReal(3, 1, changeY[1]);
                if (update(h, stepS, changeY)) {
                    showH(table, h);
                } else {
                    t.note("yᵀs is not positive: keep H as it is");
                }
                chart.add("BFGS", step, slopeDigits(g));
                if (g[0] * g[0] + g[1] * g[1] < limit) {
                    bfgsRunning = false;
                    plane.mark(bfgs, "done");
                    t.set("BFGS stopped after", step);
                }
            }
            if (descentRunning) {
                double[] p = {-sdG[0], -sdG[1]};
                double alpha = lineSearch(s, sd, sdG, p);
                sd = new double[] {sd[0] + alpha * p[0], sd[1] + alpha * p[1]};
                sdG = gradient(s, sd[0], sd[1]);
                plane.move(descent, sd[0], sd[1]);
                plane.extend("descent trail", sd[0], sd[1]);
                chart.add("steepest descent", step, slopeDigits(sdG));
                if (sdG[0] * sdG[0] + sdG[1] * sdG[1] < limit) {
                    descentRunning = false;
                    plane.mark(descent, "done");
                    t.set("steepest descent stopped after", step);
                }
            }
        }

        if (bfgsRunning || descentRunning) {
            t.note("Reached the steps limit, " + maxSteps);
        }
        return x;
    }

    public static void run(Json input, Tracer t) {
        Json given = input.get("surface");
        Surface s = new Surface(given.get(0).asDouble(), given.get(1).asDouble());
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(41, 41, (x, y) -> Fmath.log(1.0 + value(s, x, y)), false);
        int answer = plane.add(1.0, s.bend(), "minimum", "diamond");
        plane.mark(answer, "target");
        t.legend("path", "BFGS");
        t.legend("visited", "Steepest descent");
        t.note("The colours show log(1 + f); the diamond is the minimum");
        TracedGrid table = t.table("BFGS", List.of("H row 1", "H row 2", "step s", "gradient change y"),
                List.of("x", "y"));
        TracedPlot chart = t.plot("slope", List.of("steepest descent", "BFGS"), "step", "log₁₀ of the slope");
        Json start = input.get("start");
        race(plane, table, chart, t, s, new double[] {start.get(0).asDouble(), start.get(1).asDouble()},
                input.get("tolerance").asDouble(), input.get("max_steps").asInt());
    }
}
