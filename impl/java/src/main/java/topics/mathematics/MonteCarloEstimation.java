// Monte Carlo estimation: estimate pi by throwing random points at a square and counting how many land inside a quarter circle.
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MonteCarloEstimation {
    private MonteCarloEstimation() {}

    /** Points along the arc of radius 1 from (1, 0) to (0, 1), for drawing it. */
    public static List<double[]> quarterCircle(int segments) {
        List<double[]> arc = new ArrayList<>();
        for (int k = 0; k <= segments; k++) {
            double angle = Fmath.PI / 2 * k / segments;
            arc.add(new double[] {Fmath.cos(angle), Fmath.sin(angle)});
        }
        return arc;
    }

    /**
     * Return an estimate of pi from {@code count} random points in the unit square.
     * The quarter circle covers pi/4 of the square, so that is the share of points expected inside it.
     */
    public static double estimatePi(TracedPlane plane, TracedPlot chart, Tracer t, int count, Prng prng) {
        int inside = 0;
        double estimate = 0.0;
        for (int thrown = 1; thrown <= count; thrown++) {
            double x = prng.nextDouble();
            double y = prng.nextDouble();
            int point = plane.add(x, y);
            if (x * x + y * y <= 1.0) {
                inside++;
                plane.group(point, 0);
            } else {
                plane.group(point, 1);
            }
            estimate = 4.0 * inside / thrown;
            chart.add("estimate", thrown, estimate);
        }
        t.set("points", count);
        t.set("inside", inside);
        t.set("estimate", estimate);
        return estimate;
    }

    public static void run(Json input, Tracer t) {
        int points = input.get("points").asInt();
        TracedPlane plane = t.plane("square", input.get("plane"));
        plane.path("quarter circle", quarterCircle(32), false, null);
        TracedPlot chart = t.plot("running estimate", List.of("estimate", "pi"), "points", "estimate");
        chart.add("pi", 0, Fmath.PI); // the true value, drawn as a level line to compare against
        chart.add("pi", points, Fmath.PI);
        estimatePi(plane, chart, t, points, new Prng(input.get("seed").asLong()));
    }
}
