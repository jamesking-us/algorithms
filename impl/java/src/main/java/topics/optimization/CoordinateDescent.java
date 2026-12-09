// Coordinate descent: minimise along one axis at a time, raced against gradient descent from the same start.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.List;

public final class CoordinateDescent {
    private CoordinateDescent() {}

    /**
     * f = a·dx² + b·dy² + c·dx·dy with dx and dy measured from the bowl's lowest point (cx, cy). The cross term
     * c tilts the bowl away from the axes; 4ab &gt; c² keeps it a bowl.
     */
    public record Bowl(double cx, double cy, double a, double b, double c) {}

    /** The function to minimise. Lower is better. */
    public static double value(Bowl bowl, double x, double y) {
        double dx = x - bowl.cx();
        double dy = y - bowl.cy();
        return bowl.a() * dx * dx + bowl.b() * dy * dy + bowl.c() * dx * dy;
    }

    /** The slope along x and along y, as {gx, gy}. */
    public static double[] gradient(Bowl bowl, double x, double y) {
        double dx = x - bowl.cx();
        double dy = y - bowl.cy();
        return new double[] {2.0 * bowl.a() * dx + bowl.c() * dy, 2.0 * bowl.b() * dy + bowl.c() * dx};
    }

    /** The lowest point of the bowl along the horizontal line through y: where the slope along x is zero. */
    public static double bestX(Bowl bowl, double y) {
        return bowl.cx() - bowl.c() * (y - bowl.cy()) / (2.0 * bowl.a());
    }

    /** The lowest point along the vertical line through x. */
    public static double bestY(Bowl bowl, double x) {
        return bowl.cy() - bowl.c() * (x - bowl.cx()) / (2.0 * bowl.b());
    }

    /** One step of each method in turn until both have settled or the steps run out. */
    public static void race(TracedPlane plane, TracedPlot chart, Tracer t, Bowl bowl, double[] start, double rate,
            double tolerance, int maxSteps) {
        double cdX = start[0];
        double cdY = start[1];
        double gdX = start[0];
        double gdY = start[1];
        int coordinate = plane.add(cdX, cdY, "coordinate", "dot");
        plane.path("coordinate trail", List.of(new double[] {cdX, cdY}), false, "tree");
        int gradientWalker = plane.add(gdX, gdY, "gradient", "dot");
        plane.path("gradient trail", List.of(new double[] {gdX, gdY}), false, "active");
        chart.add("coordinate", 0, value(bowl, cdX, cdY));
        chart.add("gradient", 0, value(bowl, gdX, gdY));
        boolean cdRunning = true;
        boolean gdRunning = true;
        double limit = tolerance * tolerance; // compare squared slopes, so no square root is needed

        for (int step = 1; step <= maxSteps; step++) {
            if (!cdRunning && !gdRunning) {
                break;
            }
            t.set("step", step);
            if (cdRunning) {
                double[] g = gradient(bowl, cdX, cdY);
                if (g[0] * g[0] + g[1] * g[1] < limit) {
                    cdRunning = false;
                    plane.mark(coordinate, "done");
                    plane.path("line", List.of(), false, null);
                    t.set("coordinate settled after", step - 1);
                } else {
                    // Odd steps search along x, even steps along y; each jumps straight to the lowest point of its line.
                    if (step % 2 == 1) {
                        plane.path("line", List.of(new double[] {plane.xMin(), cdY}, new double[] {plane.xMax(), cdY}),
                                false, "frontier");
                        cdX = bestX(bowl, cdY);
                    } else {
                        plane.path("line", List.of(new double[] {cdX, plane.yMin()}, new double[] {cdX, plane.yMax()}),
                                false, "frontier");
                        cdY = bestY(bowl, cdX);
                    }
                    plane.move(coordinate, cdX, cdY);
                    plane.extend("coordinate trail", cdX, cdY);
                    chart.add("coordinate", step, value(bowl, cdX, cdY));
                }
            }
            if (gdRunning) {
                double[] g = gradient(bowl, gdX, gdY);
                if (g[0] * g[0] + g[1] * g[1] < limit) {
                    gdRunning = false;
                    plane.mark(gradientWalker, "done");
                    t.set("gradient settled after", step - 1);
                } else {
                    // Both coordinates at once, a fixed share of the slope; the edge of the map stops a step.
                    gdX = Math.min(Math.max(gdX - rate * g[0], plane.xMin()), plane.xMax());
                    gdY = Math.min(Math.max(gdY - rate * g[1], plane.yMin()), plane.yMax());
                    plane.move(gradientWalker, gdX, gdY);
                    plane.extend("gradient trail", gdX, gdY);
                    chart.add("gradient", step, value(bowl, gdX, gdY));
                }
            }
        }

        if (cdRunning || gdRunning) {
            t.note("Reached the steps limit, " + maxSteps);
        }
    }

    public static void run(Json input, Tracer t) {
        Json shape = input.get("bowl");
        Bowl bowl = new Bowl(shape.get(0).asDouble(), shape.get(1).asDouble(), shape.get(2).asDouble(),
                shape.get(3).asDouble(), shape.get(4).asDouble());
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(41, 41, (x, y) -> value(bowl, x, y), false);
        t.legend("frontier", "Line being searched");
        t.legend("tree", "Coordinate descent");
        t.legend("active", "Gradient descent");
        t.note("Lower is better. Coordinate descent changes one coordinate per step; gradient descent changes both");
        TracedPlot chart = t.plot("value", List.of("coordinate", "gradient"), "step", "value");
        double[] start = {input.get("start").get(0).asDouble(), input.get("start").get(1).asDouble()};
        race(plane, chart, t, bowl, start, input.get("rate").asDouble(), input.get("tolerance").asDouble(),
                input.get("max_steps").asInt());
    }
}
