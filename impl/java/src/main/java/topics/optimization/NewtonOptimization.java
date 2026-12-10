// Newton's method for minimization: model the function by its quadratic bowl and jump to the bottom.
//
// At each point take the gradient g and the Hessian H (the second derivatives) and solve
// H·d = −g for the step d. Near a minimum this squares the error at every step. Where H is not
// positive definite the bowl is a saddle or a cap and the jump goes the wrong way; the damped
// version then adds a multiple of the identity to H, and halves the step until f goes down.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.List;

public final class NewtonOptimization {
    private NewtonOptimization() {}

    private static final double LN10 = 2.302585092994046;
    private static final int MAX_HALVINGS = 30;

    /**
     * f = well·(x² − 1)² + pull·(x − 1)² + valley·(y − bend·x²)²: a double well in x, a pull towards
     * x = 1, and a valley along the curve y = bend·x².
     */
    public record Surface(double well, double pull, double valley, double bend) {}

    /** The function to minimise. Lower is better. */
    public static double value(Surface s, double x, double y) {
        double w = x * x - 1.0;
        double r = y - s.bend() * x * x;
        return s.well() * w * w + s.pull() * (x - 1.0) * (x - 1.0) + s.valley() * r * r;
    }

    /** The first derivatives: which way and how steeply f rises. */
    public static double[] gradient(Surface s, double x, double y) {
        double r = y - s.bend() * x * x;
        double gx = 4.0 * s.well() * x * (x * x - 1.0) + 2.0 * s.pull() * (x - 1.0)
                - 4.0 * s.valley() * s.bend() * x * r;
        double gy = 2.0 * s.valley() * r;
        return new double[] {gx, gy};
    }

    /** The second derivatives (hxx, hxy, hyy): how the slope itself changes. H is symmetric. */
    public static double[] hessian(Surface s, double x, double y) {
        double r = y - s.bend() * x * x;
        double hxx = s.well() * (12.0 * x * x - 4.0) + 2.0 * s.pull() - 4.0 * s.valley() * s.bend() * r
                + 8.0 * s.valley() * s.bend() * s.bend() * x * x;
        double hxy = -4.0 * s.valley() * s.bend() * x;
        double hyy = 2.0 * s.valley();
        return new double[] {hxx, hxy, hyy};
    }

    /** What the quadratic model looks like, from the signs of det H and hxx. */
    private static String shape(double hxx, double hxy, double hyy) {
        double det = hxx * hyy - hxy * hxy;
        if (det > 0) {
            return hxx > 0 ? "positive definite: a bowl" : "negative definite: a cap";
        }
        return det < 0 ? "indefinite: a saddle" : "singular: a trough";
    }

    /** log₁₀ of the length of the gradient, from its square, so that no square root is needed. */
    private static double slopeDigits(double gx, double gy) {
        double gg = Math.max(gx * gx + gy * gy, 1e-32);
        return Fmath.log(gg) / (2.0 * LN10);
    }

    private static double clamp(double v, double low, double high) {
        return Math.min(Math.max(v, low), high);
    }

    private static void show(TracedGrid table, int row, double a, double b) {
        table.setReal(row, 0, a);
        table.setReal(row, 1, b);
    }

    /** Newton's method and gradient descent from the same start, a step each in turn. Returns Newton's point. */
    public static double[] race(TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t, Surface s,
            double startX, double startY, boolean damped, double rate, double tolerance, int maxSteps) {
        double limit = tolerance * tolerance; // compare squared lengths, so no square root is needed
        double x = startX;
        double y = startY;
        int newton = plane.add(x, y, "Newton", "dot");
        plane.path("Newton trail", List.of(new double[] {x, y}), false, "path");
        double gdX = startX;
        double gdY = startY;
        int descent = plane.add(gdX, gdY, "gradient descent", "dot");
        plane.path("descent trail", List.of(new double[] {gdX, gdY}), false, "visited");
        double[] g = gradient(s, x, y);
        chart.add("Newton", 0, slopeDigits(g[0], g[1]));
        chart.add("gradient descent", 0, slopeDigits(g[0], g[1]));
        boolean newtonRunning = g[0] * g[0] + g[1] * g[1] >= limit;
        boolean descentRunning = newtonRunning;

        for (int step = 1; step <= maxSteps; step++) {
            if (!newtonRunning && !descentRunning) {
                break;
            }
            t.set("step", step);
            if (newtonRunning) {
                plane.probe(newton);
                g = gradient(s, x, y);
                double gx = g[0];
                double gy = g[1];
                double[] h = hessian(s, x, y);
                double hxx = h[0];
                double hxy = h[1];
                double hyy = h[2];
                show(table, 0, gx, gy);
                show(table, 1, hxx, hxy);
                show(table, 2, hxy, hyy);
                t.set("Hessian", shape(hxx, hxy, hyy));
                // Damping: shift H by a multiple of the identity until it is a bowl.
                double shift = 0.0;
                if (damped) {
                    while (!(hxx + shift > 0 && (hxx + shift) * (hyy + shift) - hxy * hxy > 0)) {
                        shift = shift == 0.0 ? 1.0 : 2.0 * shift;
                    }
                    t.set("shift", shift);
                }
                double a = hxx + shift;
                double d = hyy + shift;
                double det = a * d - hxy * hxy;
                if (det == 0.0) {
                    t.note("The Hessian is singular: H·d = −g has no single solution");
                    newtonRunning = false;
                } else {
                    // Solve H·d = −g by Cramer's rule.
                    double dx = -(d * gx - hxy * gy) / det;
                    double dy = -(a * gy - hxy * gx) / det;
                    show(table, 3, dx, dy);
                    double alpha = 1.0;
                    if (damped) { // halve the step until f goes down
                        double here = value(s, x, y);
                        int halvings = 0;
                        while (value(s, x + alpha * dx, y + alpha * dy) > here && halvings < MAX_HALVINGS) {
                            alpha = alpha / 2.0;
                            halvings++;
                        }
                        t.set("step length", alpha);
                    }
                    double nx = clamp(x + alpha * dx, plane.xMin(), plane.xMax());
                    double ny = clamp(y + alpha * dy, plane.yMin(), plane.yMax());
                    plane.path("Newton step", List.of(new double[] {x, y}, new double[] {nx, ny}), false, "frontier");
                    x = nx;
                    y = ny;
                    plane.move(newton, x, y);
                    plane.extend("Newton trail", x, y);
                    g = gradient(s, x, y);
                    chart.add("Newton", step, slopeDigits(g[0], g[1]));
                    if (g[0] * g[0] + g[1] * g[1] < limit) {
                        newtonRunning = false;
                        plane.path("Newton step", List.of(), false, null);
                        double[] c = hessian(s, x, y);
                        t.set("Hessian", shape(c[0], c[1], c[2]));
                        plane.mark(newton, c[0] * c[2] - c[1] * c[1] > 0 && c[0] > 0 ? "done" : "rejected");
                        t.set("Newton stopped after", step);
                    }
                }
            }
            if (descentRunning) {
                g = gradient(s, gdX, gdY);
                gdX = clamp(gdX - rate * g[0], plane.xMin(), plane.xMax());
                gdY = clamp(gdY - rate * g[1], plane.yMin(), plane.yMax());
                plane.move(descent, gdX, gdY);
                plane.extend("descent trail", gdX, gdY);
                g = gradient(s, gdX, gdY);
                chart.add("gradient descent", step, slopeDigits(g[0], g[1]));
                if (g[0] * g[0] + g[1] * g[1] < limit) {
                    descentRunning = false;
                    plane.mark(descent, "done");
                    t.set("gradient descent stopped after", step);
                }
            }
        }

        if (newtonRunning || descentRunning) {
            t.note("Reached the steps limit, " + maxSteps);
        }
        return new double[] {x, y};
    }

    public static void run(Json input, Tracer t) {
        Json given = input.get("surface");
        Surface s = new Surface(given.get(0).asDouble(), given.get(1).asDouble(), given.get(2).asDouble(),
                given.get(3).asDouble());
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(41, 41, (x, y) -> Fmath.log(1.0 + value(s, x, y)), false);
        t.legend("path", "Newton's method");
        t.legend("visited", "Gradient descent");
        t.legend("frontier", "Newton step");
        t.legend("done", "Minimum");
        t.legend("rejected", "Not a minimum");
        t.note("The colours show log(1 + f), so that the floor of a deep valley stands out");
        TracedGrid table = t.table("Newton", List.of("gradient g", "Hessian row 1", "Hessian row 2", "step d"),
                List.of("x", "y"));
        TracedPlot chart = t.plot("slope", List.of("gradient descent", "Newton"), "step", "log₁₀ of the slope");
        Json start = input.get("start");
        race(plane, table, chart, t, s, start.get(0).asDouble(), start.get(1).asDouble(),
                input.get("damped").asBoolean(), input.get("rate").asDouble(), input.get("tolerance").asDouble(),
                input.get("max_steps").asInt());
    }
}
