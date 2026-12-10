// Lagrange multipliers: minimise f(x, y) on the curve g(x, y) = 0 by Newton's method on the Lagrangian.
//
// At a constrained minimum the contour line of f through the point touches the constraint curve,
// so the two gradients are parallel: ∇f = λ·∇g for some number λ, the multiplier. Together with
// g = 0 that is three equations in x, y and λ. They say the Lagrangian L = f − λ·g is flat in all
// three directions, and Newton's method solves them: a 3-by-3 linear system per step.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LagrangeMultipliers {
    private LagrangeMultipliers() {}

    private static final double LN10 = 2.302585092994046;
    /** Corners of the polygons drawn for circles and ellipses. */
    private static final int RING = 48;
    /** Gradients are drawn this many times their length. */
    private static final double ARROW = 0.25;

    /** f = (x − a)² + stretch·(y − b)²: elliptical contour lines round (a, b). */
    public record Objective(double a, double b, double stretch) {}

    /** g = curve·(x² + y²) + u·x + v·y − w: a circle, or a line if curve is 0. */
    public record Constraint(double curve, double u, double v, double w) {}

    /**
     * The square root by Newton's iteration, written out so that all four languages get the same digits.
     *
     * <p>Starting above the root, each step at least halves the distance to it, and 60 steps are plenty
     * for the sizes met here. In your own code, call the library's sqrt.
     */
    public static double squareRoot(double value) {
        if (value <= 0.0) {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int k = 0; k < 60; k++) {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    public static double fValue(Objective o, double x, double y) {
        return (x - o.a()) * (x - o.a()) + o.stretch() * (y - o.b()) * (y - o.b());
    }

    private static double[] fGradient(Objective o, double x, double y) {
        return new double[] {2.0 * (x - o.a()), 2.0 * o.stretch() * (y - o.b())};
    }

    private static double gValue(Constraint c, double x, double y) {
        return c.curve() * (x * x + y * y) + c.u() * x + c.v() * y - c.w();
    }

    private static double[] gGradient(Constraint c, double x, double y) {
        return new double[] {2.0 * c.curve() * x + c.u(), 2.0 * c.curve() * y + c.v()};
    }

    /** The determinant of a 3-by-3 matrix, expanded along the first row. */
    public static double det3(double[][] m) {
        return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
                + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    }

    /** Solve m·d = rhs by Cramer's rule; null if m is singular. */
    public static double[] solve3(double[][] m, double[] rhs) {
        double det = det3(m);
        if (det == 0.0) {
            return null;
        }
        double[] answer = new double[3];
        for (int col = 0; col < 3; col++) {
            double[][] swapped = new double[3][3];
            for (int r = 0; r < 3; r++) {
                for (int c = 0; c < 3; c++) {
                    swapped[r][c] = c == col ? rhs[r] : m[r][c];
                }
            }
            answer[col] = det3(swapped) / det;
        }
        return answer;
    }

    /** Points along g = 0: a circle, or a line long enough to cross the plane. */
    private static List<double[]> constraintCurve(TracedPlane plane, Constraint con, List<double[]> ring) {
        List<double[]> out = new ArrayList<>();
        if (con.curve() != 0.0) {
            double cx = -con.u() / (2.0 * con.curve());
            double cy = -con.v() / (2.0 * con.curve());
            double r = squareRoot(con.w() / con.curve() + cx * cx + cy * cy);
            for (double[] p : ring) {
                out.add(new double[] {cx + r * p[0], cy + r * p[1]});
            }
            return out;
        }
        // u·x + v·y = w: the point nearest the origin, then far along the line both ways.
        double n2 = con.u() * con.u() + con.v() * con.v();
        double px = con.u() * con.w() / n2;
        double py = con.v() * con.w() / n2;
        double reach = (plane.xMax() - plane.xMin() + plane.yMax() - plane.yMin()) / squareRoot(n2);
        out.add(new double[] {px - reach * con.v(), py + reach * con.u()});
        out.add(new double[] {px + reach * con.v(), py - reach * con.u()});
        return out;
    }

    /** The contour line f = level: an ellipse round (a, b). */
    private static List<double[]> levelSet(Objective o, double level, List<double[]> ring) {
        double rx = squareRoot(level);
        double ry = squareRoot(level / o.stretch());
        List<double[]> out = new ArrayList<>();
        for (double[] p : ring) {
            out.add(new double[] {o.a() + rx * p[0], o.b() + ry * p[1]});
        }
        return out;
    }

    /** Newton's method on ∇L = 0, where L = f − λ·g. Returns x, y and λ. */
    public static double[] newtonLagrange(TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t,
            Objective obj, Constraint con, double startX, double startY, double tolerance, int maxSteps,
            List<double[]> ring) {
        double curve = con.curve();
        double stretch = obj.stretch();
        double x = startX;
        double y = startY;
        // The first multiplier: the λ that brings λ·∇g closest to ∇f at the start (least squares).
        double[] f = fGradient(obj, x, y);
        double[] n = gGradient(con, x, y);
        double gg = n[0] * n[0] + n[1] * n[1];
        double lam = gg > 0.0 ? (f[0] * n[0] + f[1] * n[1]) / gg : 0.0;
        int point = plane.add(x, y, "x", "dot");
        plane.path("trail", List.of(new double[] {x, y}), false, "path");
        for (int step = 0; step <= maxSteps; step++) {
            f = fGradient(obj, x, y);
            n = gGradient(con, x, y);
            double fx = f[0];
            double fy = f[1];
            double gx = n[0];
            double gy = n[1];
            double g = gValue(con, x, y);
            // ∇L: how far from flat the Lagrangian is. All three parts are zero at a solution.
            double lx = fx - lam * gx;
            double ly = fy - lam * gy;
            table.setReal(0, 0, x);
            table.setReal(0, 1, y);
            table.setReal(0, 2, lam);
            table.setReal(1, 0, lx);
            table.setReal(1, 1, ly);
            table.setReal(1, 2, -g);
            plane.path("level set of f", levelSet(obj, fValue(obj, x, y), ring), true, "frontier");
            plane.path("∇f", List.of(new double[] {x, y}, new double[] {x + ARROW * fx, y + ARROW * fy}), false,
                    "active");
            plane.path("λ·∇g", List.of(new double[] {x, y}, new double[] {x + ARROW * lam * gx, y + ARROW * lam * gy}),
                    false, "pivot");
            t.set("∇f × ∇g", fx * gy - fy * gx);
            double residual = lx * lx + ly * ly + g * g;
            chart.add("residual", step, Fmath.log(Math.max(residual, 1e-32)) / (2.0 * LN10));
            if (residual < tolerance * tolerance) {
                t.set("steps", step);
                // Second-order check: is f curving up or down along the constraint? Walk along its tangent.
                double tx = -gy;
                double ty = gx;
                double bend = 2.0 * (1.0 - lam * curve) * tx * tx + 2.0 * (stretch - lam * curve) * ty * ty;
                if (bend > 0) {
                    plane.mark(point, "done");
                    t.note("∇f = λ·∇g and g = 0, and f curves up along the constraint: a constrained minimum");
                } else {
                    plane.mark(point, "rejected");
                    t.note("∇f = λ·∇g and g = 0, but f curves down along the constraint: this is not a minimum");
                }
                return new double[] {x, y, lam};
            }
            if (step == maxSteps) {
                break;
            }
            t.set("step", step + 1);
            // The Jacobian of (Lx, Ly, −g) with respect to (x, y, λ).
            double[][] jacobian = {
                {2.0 - lam * 2.0 * curve, 0.0, -gx},
                {0.0, 2.0 * stretch - lam * 2.0 * curve, -gy},
                {-gx, -gy, 0.0},
            };
            double[] d = solve3(jacobian, new double[] {-lx, -ly, g});
            if (d == null) {
                t.note("The Newton system is singular here: stop");
                return new double[] {x, y, lam};
            }
            x = x + d[0];
            y = y + d[1];
            lam = lam + d[2];
            if (!(plane.xMin() <= x && x <= plane.xMax() && plane.yMin() <= y && y <= plane.yMax())) {
                t.note("Newton's step has left the map: this start is too far from a solution");
                return new double[] {x, y, lam};
            }
            plane.move(point, x, y);
            plane.extend("trail", x, y);
        }
        t.note("Reached the steps limit, " + maxSteps);
        return new double[] {x, y, lam};
    }

    public static void run(Json input, Tracer t) {
        Json o = input.get("objective");
        Json c = input.get("constraint");
        Objective obj = new Objective(o.get(0).asDouble(), o.get(1).asDouble(), o.get(2).asDouble());
        Constraint con = new Constraint(c.get(0).asDouble(), c.get(1).asDouble(), c.get(2).asDouble(),
                c.get(3).asDouble());
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(41, 41, (x, y) -> fValue(obj, x, y), false);
        List<double[]> ring = new ArrayList<>();
        for (int k = 0; k < RING; k++) {
            ring.add(new double[] {Fmath.cos(2.0 * Fmath.PI * k / RING), Fmath.sin(2.0 * Fmath.PI * k / RING)});
        }
        t.legend("tree", "Constraint g = 0");
        t.legend("frontier", "Contour line of f");
        t.legend("active", "∇f");
        t.legend("pivot", "λ·∇g");
        t.legend("done", "Constrained minimum");
        t.legend("rejected", "Not a minimum");
        plane.path("g = 0", constraintCurve(plane, con, ring), con.curve() != 0.0, "tree");
        int centre = plane.add(obj.a(), obj.b(), "lowest f", "diamond");
        plane.mark(centre, "target");
        TracedGrid table = t.table("Newton on the Lagrangian", List.of("x, y, λ", "∇L"), List.of("x", "y", "λ"));
        TracedPlot chart = t.plot("residual", List.of("residual"), "step", "log₁₀ of |∇L|");
        Json start = input.get("start");
        newtonLagrange(plane, table, chart, t, obj, con, start.get(0).asDouble(), start.get(1).asDouble(),
                input.get("tolerance").asDouble(), input.get("max_steps").asInt(), ring);
    }
}
