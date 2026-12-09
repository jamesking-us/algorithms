// Nelder-Mead: move a triangle downhill by reflecting, expanding, contracting and shrinking it, using values alone.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class NelderMead {
    private NelderMead() {}

    /**
     * With dx and dy measured from (cx, cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)². The first three
     * terms make a tilted bowl; the last bends its floor into a curved valley along y = x².
     */
    public record Surface(double cx, double cy, double a, double b, double c, double bend) {}

    private static final double REFLECT = 1.0; // the reflected point is as far beyond the centroid as the worst corner is before it
    private static final double EXPAND = 2.0; // an expansion goes twice as far
    private static final double CONTRACT = 0.5; // a contraction goes half as far
    private static final double SHRINK = 0.5; // a shrink halves every corner's distance to the best one

    /** The function to minimise. Lower is better. */
    public static double value(Surface s, double x, double y) {
        double dx = x - s.cx();
        double dy = y - s.cy();
        double ridge = y - x * x;
        return s.a() * dx * dx + s.b() * dy * dy + s.c() * dx * dy + s.bend() * ridge * ridge;
    }

    /** The corners from best (lowest value) to worst. Of equal values the earlier corner ranks higher. */
    public static int[] ranking(double[] values) {
        int[] order = {0, 1, 2};
        for (int i = 1; i < 3; i++) {
            for (int k = i; k > 0 && values[order[k]] < values[order[k - 1]]; k--) {
                int swap = order[k];
                order[k] = order[k - 1];
                order[k - 1] = swap;
            }
        }
        return order;
    }

    private static List<double[]> triangle(double[] xs, double[] ys) {
        return List.of(new double[] {xs[0], ys[0]}, new double[] {xs[1], ys[1]}, new double[] {xs[2], ys[2]});
    }

    /** Improve the triangle until its corners' values differ by less than the tolerance. Return the best corner, as {x, y}. */
    public static double[] nelderMead(TracedPlane plane, TracedPlot chart, Tracer t, Surface surface, double[][] start,
            double tolerance, int maxIterations) {
        double[] xs = new double[3];
        double[] ys = new double[3];
        double[] values = new double[3];
        int[] corners = new int[3];
        for (int k = 0; k < 3; k++) {
            xs[k] = start[k][0];
            ys[k] = start[k][1];
            corners[k] = plane.add(xs[k], ys[k], String.valueOf("ABC".charAt(k)), "dot");
            plane.probe(corners[k]);
            values[k] = value(surface, xs[k], ys[k]);
        }
        plane.path("simplex", triangle(xs, ys), true, null);
        String[] roles = {"idle", "idle", "idle"};
        int evaluations = 3;

        for (int iteration = 0; iteration <= maxIterations; iteration++) {
            int[] rank = ranking(values);
            int best = rank[0];
            int middle = rank[1];
            int worst = rank[2];
            // Colour the best and the worst corner, changing only the marks that are out of date.
            int[] who = {best, middle, worst};
            String[] wanted = {"done", "idle", "active"};
            for (int k = 0; k < 3; k++) {
                if (!roles[who[k]].equals(wanted[k])) {
                    roles[who[k]] = wanted[k];
                    plane.mark(corners[who[k]], wanted[k]);
                }
            }
            chart.add("best value", iteration, values[best]);
            if (values[worst] - values[best] < tolerance) {
                t.note("The corners' values agree to within the tolerance: the triangle has closed in on a minimum");
                break;
            }
            if (iteration == maxIterations) {
                t.note("Reached the iterations limit, " + maxIterations);
                break;
            }
            t.set("iteration", iteration + 1);

            // Everything happens on the line from the worst corner through the centroid of the other two.
            double ox = (xs[best] + xs[middle]) / 2.0;
            double oy = (ys[best] + ys[middle]) / 2.0;
            double rx = ox + REFLECT * (ox - xs[worst]);
            double ry = oy + REFLECT * (oy - ys[worst]);
            int reflected = plane.add(rx, ry, "reflect", "diamond");
            plane.probe(reflected);
            double reflectedValue = value(surface, rx, ry);
            evaluations++;
            List<Integer> trials = new ArrayList<>(List.of(reflected));
            double newX = rx;
            double newY = ry;
            double newValue = reflectedValue;
            String move = "reflect";

            if (reflectedValue < values[best]) {
                // Better than every corner: this direction is good, so try going twice as far.
                double ex = ox + EXPAND * (rx - ox);
                double ey = oy + EXPAND * (ry - oy);
                int expanded = plane.add(ex, ey, "expand", "diamond");
                plane.probe(expanded);
                double expandedValue = value(surface, ex, ey);
                evaluations++;
                trials.add(expanded);
                if (expandedValue < reflectedValue) {
                    plane.mark(reflected, "rejected");
                    newX = ex;
                    newY = ey;
                    newValue = expandedValue;
                    move = "expand";
                } else {
                    plane.mark(expanded, "rejected");
                }
            } else if (reflectedValue >= values[middle]) {
                // No better than the middle corner: the step was too long. Try a point between.
                double cx;
                double cy;
                double toBeat;
                if (reflectedValue < values[worst]) {
                    cx = ox + CONTRACT * (rx - ox); // outside: halfway out towards the reflected point
                    cy = oy + CONTRACT * (ry - oy);
                    toBeat = reflectedValue;
                } else {
                    cx = ox + CONTRACT * (xs[worst] - ox); // inside: halfway back towards the worst corner
                    cy = oy + CONTRACT * (ys[worst] - oy);
                    toBeat = values[worst];
                }
                int contracted = plane.add(cx, cy, "contract", "diamond");
                plane.probe(contracted);
                double contractedValue = value(surface, cx, cy);
                evaluations++;
                trials.add(contracted);
                plane.mark(reflected, "rejected");
                if (contractedValue < toBeat) {
                    newX = cx;
                    newY = cy;
                    newValue = contractedValue;
                    move = "contract";
                } else {
                    plane.mark(contracted, "rejected");
                    move = "shrink";
                }
            }

            t.set("move", move);
            if (move.equals("shrink")) {
                // Nothing on the line helps: pull both other corners halfway towards the best one.
                plane.removeAll(trials);
                for (int k : new int[] {middle, worst}) {
                    xs[k] = xs[best] + SHRINK * (xs[k] - xs[best]);
                    ys[k] = ys[best] + SHRINK * (ys[k] - ys[best]);
                    plane.move(corners[k], xs[k], ys[k]);
                    plane.probe(corners[k]);
                    values[k] = value(surface, xs[k], ys[k]);
                    evaluations++;
                }
            } else {
                // The worst corner jumps to the accepted point.
                xs[worst] = newX;
                ys[worst] = newY;
                values[worst] = newValue;
                plane.move(corners[worst], newX, newY);
                plane.removeAll(trials);
            }
            plane.path("simplex", triangle(xs, ys), true, null);
            t.set("evaluations", evaluations);
        }

        int best = ranking(values)[0];
        plane.mark(corners[best], "path");
        return new double[] {xs[best], ys[best]};
    }

    public static void run(Json input, Tracer t) {
        Json shape = input.get("surface");
        Surface surface = new Surface(shape.get(0).asDouble(), shape.get(1).asDouble(), shape.get(2).asDouble(),
                shape.get(3).asDouble(), shape.get(4).asDouble(), shape.get(5).asDouble());
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(41, 41, (x, y) -> value(surface, x, y), false);
        t.legend("done", "Best corner");
        t.legend("active", "Worst corner");
        t.note("Lower is better. The method sees only values at points, never a slope");
        TracedPlot chart = t.plot("progress", List.of("best value"), "iteration", "value");
        double[][] start = new double[3][];
        for (int k = 0; k < 3; k++) {
            start[k] = new double[] {input.get("start").get(k).get(0).asDouble(), input.get("start").get(k).get(1).asDouble()};
        }
        nelderMead(plane, chart, t, surface, start, input.get("tolerance").asDouble(), input.get("max_iterations").asInt());
    }
}
