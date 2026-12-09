// Conjugate gradient: solve A·x = b for a symmetric positive definite A, raced against steepest descent.
//
// Solving A·x = b is the same as minimising f(x) = ½·xᵀ·A·x − bᵀ·x: its gradient is A·x − b, so
// the residual r = b − A·x points straight downhill and is zero exactly at the solution.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.List;

public final class ConjugateGradient {
    private ConjugateGradient() {}

    /** The matrix-vector product A·v. */
    public static double[] times(double[][] a, double[] v) {
        return new double[] {a[0][0] * v[0] + a[0][1] * v[1], a[1][0] * v[0] + a[1][1] * v[1]};
    }

    public static double dot(double[] u, double[] v) {
        return u[0] * v[0] + u[1] * v[1];
    }

    /** f(x) = ½·xᵀ·A·x − bᵀ·x, the bowl both methods go down. */
    public static double energy(double[][] a, double[] b, double x, double y) {
        double[] v = {x, y};
        return 0.5 * dot(v, times(a, v)) - dot(b, v);
    }

    /** r = b − A·x: how far A·x is from b, and the downhill direction. */
    public static double[] residual(double[][] a, double[] b, double[] x) {
        double[] ax = times(a, x);
        return new double[] {b[0] - ax[0], b[1] - ax[1]};
    }

    private static void show(TracedGrid vectors, int row, double[] v) {
        vectors.setReal(row, 0, v[0]);
        vectors.setReal(row, 1, v[1]);
    }

    /** Run both methods from the same start, one step each in turn, until the residual is below the tolerance. */
    public static void race(TracedPlane plane, TracedGrid vectors, TracedPlot chart, Tracer t, double[][] a, double[] b,
            double[] start, double tolerance, int maxSteps) {
        double limit = tolerance * tolerance; // compare squared lengths, so no square root is needed

        // Conjugate gradient: the first direction is the residual itself.
        double[] x = start.clone();
        double[] r = residual(a, b, x);
        double[] p = r.clone();
        double rr = dot(r, r);
        show(vectors, 0, x);
        show(vectors, 1, r);
        show(vectors, 2, p);
        int cg = plane.add(x[0], x[1], "conjugate gradient", "dot");
        plane.path("conjugate gradient trail", List.of(new double[] {x[0], x[1]}), false, "tree");
        chart.add("conjugate gradient", 0, rr);

        // Steepest descent: always along the residual, as far as the bowl keeps going down.
        double[] sdX = start.clone();
        double[] sdR = residual(a, b, sdX);
        double sdRr = dot(sdR, sdR);
        int sd = plane.add(sdX[0], sdX[1], "steepest descent", "dot");
        plane.path("steepest descent trail", List.of(new double[] {sdX[0], sdX[1]}), false, "active");
        chart.add("steepest descent", 0, sdRr);

        boolean cgRunning = rr >= limit;
        boolean sdRunning = sdRr >= limit;
        for (int step = 1; step <= maxSteps; step++) {
            if (!cgRunning && !sdRunning) {
                break;
            }
            t.set("step", step);
            if (cgRunning) {
                double[] ap = times(a, p);
                // Go along p to the lowest point of the bowl on that line.
                double alpha = rr / dot(p, ap);
                t.set("alpha", alpha);
                plane.path("direction", List.of(new double[] {x[0], x[1]},
                        new double[] {x[0] + alpha * p[0], x[1] + alpha * p[1]}), false, "frontier");
                x = new double[] {x[0] + alpha * p[0], x[1] + alpha * p[1]};
                r = new double[] {r[0] - alpha * ap[0], r[1] - alpha * ap[1]};
                show(vectors, 0, x);
                show(vectors, 1, r);
                plane.move(cg, x[0], x[1]);
                plane.extend("conjugate gradient trail", x[0], x[1]);
                double rrNext = dot(r, r);
                chart.add("conjugate gradient", step, rrNext);
                if (rrNext < limit) {
                    cgRunning = false;
                    plane.mark(cg, "done");
                    plane.path("direction", List.of(), false, null);
                    t.set("conjugate gradient solved after", step);
                } else {
                    // The next direction: the new residual plus a share of the old direction, chosen so that
                    // the two are conjugate (pᵀ·A·p_next = 0) and no later step undoes the progress made along p.
                    double beta = rrNext / rr;
                    t.set("beta", beta);
                    p = new double[] {r[0] + beta * p[0], r[1] + beta * p[1]};
                    show(vectors, 2, p);
                    rr = rrNext;
                }
            }
            if (sdRunning) {
                double[] ar = times(a, sdR);
                double alpha = sdRr / dot(sdR, ar);
                sdX = new double[] {sdX[0] + alpha * sdR[0], sdX[1] + alpha * sdR[1]};
                sdR = new double[] {sdR[0] - alpha * ar[0], sdR[1] - alpha * ar[1]};
                sdRr = dot(sdR, sdR);
                plane.move(sd, sdX[0], sdX[1]);
                plane.extend("steepest descent trail", sdX[0], sdX[1]);
                chart.add("steepest descent", step, sdRr);
                if (sdRr < limit) {
                    sdRunning = false;
                    plane.mark(sd, "done");
                    t.set("steepest descent solved after", step);
                }
            }
        }

        if (cgRunning || sdRunning) {
            t.note("Reached the steps limit, " + maxSteps);
        }
    }

    public static void run(Json input, Tracer t) {
        Json m = input.get("matrix");
        double[][] a = {
            {m.get(0).get(0).asDouble(), m.get(0).get(1).asDouble()},
            {m.get(1).get(0).asDouble(), m.get(1).get(1).asDouble()},
        };
        double[] b = {input.get("rhs").get(0).asDouble(), input.get("rhs").get(1).asDouble()};
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(41, 41, (x, y) -> energy(a, b, x, y), false);
        // The exact answer, by Cramer's rule, so the reader can see where both walks are going.
        double det = a[0][0] * a[1][1] - a[0][1] * a[1][0];
        int answer = plane.add((b[0] * a[1][1] - a[0][1] * b[1]) / det, (a[0][0] * b[1] - b[0] * a[1][0]) / det,
                "solution", "diamond");
        plane.mark(answer, "target");
        t.legend("frontier", "Search direction");
        t.legend("tree", "Conjugate gradient");
        t.legend("active", "Steepest descent");
        t.note("Solving A·x = b is going down the bowl ½·xᵀAx − bᵀx; the residual b − A·x points downhill");
        TracedGrid vectors = t.table("conjugate gradient", List.of("x", "residual r", "direction p"), List.of("1", "2"));
        TracedPlot chart = t.plot("residual", List.of("conjugate gradient", "steepest descent"), "step",
                "squared length of the residual");
        double[] start = {input.get("start").get(0).asDouble(), input.get("start").get(1).asDouble()};
        race(plane, vectors, chart, t, a, b, start, input.get("tolerance").asDouble(), input.get("max_steps").asInt());
    }
}
