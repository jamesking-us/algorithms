// Backtracking line search: halve a trial step until it lowers the function by enough (the Armijo condition),
// then take it.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BacktrackingLineSearch {
    private BacktrackingLineSearch() {}

    /**
     * With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)²: a tilted bowl whose
     * floor the last term bends.
     */
    public record Surface(double cx, double cy, double a, double b, double c, double bend) {}

    private static final int SAMPLES = 32; // points on the drawn slice
    private static final int MAX_HALVINGS = 30;

    /** The function to minimise. Lower is better. */
    public static double value(Surface s, double x, double y) {
        double dx = x - s.cx();
        double dy = y - s.cy();
        double ridge = y - x * x;
        return s.a() * dx * dx + s.b() * dy * dy + s.c() * dx * dy + s.bend() * ridge * ridge;
    }

    /** The slope along x and along y, as {gx, gy}. */
    public static double[] gradient(Surface s, double x, double y) {
        double dx = x - s.cx();
        double dy = y - s.cy();
        double ridge = y - x * x;
        return new double[] {
            2.0 * s.a() * dx + s.c() * dy - 4.0 * s.bend() * x * ridge, 2.0 * s.b() * dy + s.c() * dx + 2.0 * s.bend() * ridge,
        };
    }

    private static double clamp(double v, double low, double high) {
        return Math.min(Math.max(v, low), high);
    }

    /**
     * Gradient descent whose every step length is found by backtracking. Return where it stops, as {x, y}.
     *
     * <p>The slice shows the function along the downhill direction, rescaled so that the first trial step is 1
     * wide and the drop the slope predicts for it is 1 deep: the tangent line always runs from (0, 0) to
     * (1, −1), and the Armijo line from (0, 0) to (1, −sufficient).
     */
    public static double[] descend(TracedPlane landscape, TracedPlane slice, TracedPlot chart, Tracer t, Surface surface,
            double[] start, double firstStep, double sufficient, double tolerance, int maxSteps) {
        double x = start[0];
        double y = start[1];
        int walker = landscape.add(x, y, "x", "dot");
        landscape.path("trail", List.of(new double[] {x, y}), false, "path");
        double here = value(surface, x, y);
        chart.add("value", 0, here);
        double limit = tolerance * tolerance; // compare squared slopes, so no square root is needed
        List<Integer> trials = new ArrayList<>();
        int evaluations = 0;

        for (int step = 1; step <= maxSteps; step++) {
            landscape.probe(walker);
            double[] g = gradient(surface, x, y);
            double gx = g[0];
            double gy = g[1];
            double slope2 = gx * gx + gy * gy; // the slope along the downhill direction is −slope2
            if (slope2 < limit) {
                t.note("The slope is below the tolerance: stop");
                return new double[] {x, y};
            }
            t.set("step", step);
            slice.removeAll(trials);
            trials = new ArrayList<>();
            double scale = firstStep * slope2; // the drop the tangent predicts for the first trial step
            List<double[]> curve = new ArrayList<>();
            for (int k = 0; k <= SAMPLES; k++) {
                double share = (double) k / SAMPLES;
                double along = value(surface, x - firstStep * share * gx, y - firstStep * share * gy);
                curve.add(new double[] {share, clamp((along - here) / scale, slice.yMin(), slice.yMax())});
            }
            slice.path("f along the step", curve, false, null);

            double alpha = firstStep;
            int halvings = 0;
            int trial = landscape.add(x, y, "trial", "diamond");
            double tx;
            double ty;
            double there;
            while (true) {
                tx = x - alpha * gx;
                ty = y - alpha * gy;
                landscape.move(trial, clamp(tx, landscape.xMin(), landscape.xMax()),
                        clamp(ty, landscape.yMin(), landscape.yMax()));
                there = value(surface, tx, ty);
                evaluations++;
                int point = slice.add(alpha / firstStep, clamp((there - here) / scale, slice.yMin(), slice.yMax()), null,
                        "diamond");
                slice.probe(point);
                trials.add(point);
                // Armijo: the step must achieve at least a fixed share of the drop the slope promises.
                if (there <= here - sufficient * alpha * slope2) {
                    slice.mark(point, "done");
                    break;
                }
                slice.mark(point, "rejected");
                if (halvings == MAX_HALVINGS) {
                    t.note("The step has shrunk to nothing without enough decrease: stop");
                    landscape.remove(trial);
                    return new double[] {x, y};
                }
                alpha = alpha / 2.0;
                halvings++;
            }
            t.set("halvings", halvings);
            t.set("step size", alpha);
            t.set("evaluations", evaluations);
            landscape.remove(trial);
            x = tx;
            y = ty;
            here = there;
            landscape.move(walker, x, y);
            landscape.extend("trail", x, y);
            chart.add("value", step, here);
        }

        t.note("Reached the steps limit, " + maxSteps);
        return new double[] {x, y};
    }

    public static void run(Json input, Tracer t) {
        Json shape = input.get("surface");
        Surface surface = new Surface(shape.get(0).asDouble(), shape.get(1).asDouble(), shape.get(2).asDouble(),
                shape.get(3).asDouble(), shape.get(4).asDouble(), shape.get(5).asDouble());
        TracedPlane landscape = t.plane("landscape", input.get("plane"));
        landscape.setField(41, 41, (x, y) -> value(surface, x, y), false);
        TracedPlane slice = t.plane("slice", input.get("slice"));
        double sufficient = input.get("sufficient").asDouble();
        slice.path("tangent", List.of(new double[] {0.0, 0.0}, new double[] {1.0, -1.0}), false, null);
        slice.path("Armijo line", List.of(new double[] {0.0, 0.0}, new double[] {1.0, -sufficient}), false, "frontier");
        t.legend("frontier", "Armijo line");
        t.legend("done", "Accepted step");
        t.note("Lower is better. Each step goes downhill; the slice below shows the function along that direction");
        TracedPlot chart = t.plot("value", List.of("value"), "step", "value");
        double[] start = {input.get("start").get(0).asDouble(), input.get("start").get(1).asDouble()};
        descend(landscape, slice, chart, t, surface, start, input.get("first_step").asDouble(), sufficient,
                input.get("tolerance").asDouble(), input.get("max_steps").asInt());
    }
}
