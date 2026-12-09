// Gradient descent: walk downhill, each step in proportion to the slope, until the ground is flat.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.List;

public final class GradientDescent {
    private GradientDescent() {}

    /** A bowl: its lowest point (cx, cy) and how steeply it rises along x (a) and along y (b). */
    public record Bowl(double cx, double cy, double a, double b) {}

    /** The function to minimise: zero at the bowl's centre and rising in every direction. Lower is better. */
    public static double value(Bowl bowl, double x, double y) {
        double dx = x - bowl.cx();
        double dy = y - bowl.cy();
        return bowl.a() * dx * dx + bowl.b() * dy * dy;
    }

    /** The slope at a position, as {along x, along y}: how fast the value rises. It points uphill. */
    public static double[] gradient(Bowl bowl, double x, double y) {
        return new double[] {2.0 * bowl.a() * (x - bowl.cx()), 2.0 * bowl.b() * (y - bowl.cy())};
    }

    /** Step downhill from the start until the slope is below the tolerance or the steps run out. Return {x, y}. */
    public static double[] gradientDescent(TracedPlane plane, TracedPlot chart, Tracer t, Bowl bowl, double[] start,
            double rate, double tolerance, int maxSteps) {
        double x = start[0];
        double y = start[1];
        int guess = plane.add(x, y, "guess", "dot");
        plane.path("trail", List.of(new double[] {x, y}), false, null);
        chart.add("value", 0, value(bowl, x, y));

        for (int step = 1; step <= maxSteps; step++) {
            t.set("step", step);
            plane.probe(guess);
            double[] g = gradient(bowl, x, y);
            double slope = Math.sqrt(g[0] * g[0] + g[1] * g[1]);
            t.set("slope", slope);
            if (slope < tolerance) {
                plane.mark(guess, "done");
                return new double[] {x, y};
            }

            // Step against the gradient: downhill, and further where the ground is steeper.
            x = x - rate * g[0];
            y = y - rate * g[1];
            // A step that would leave the map stops at its edge.
            x = Math.min(Math.max(x, plane.xMin()), plane.xMax());
            y = Math.min(Math.max(y, plane.yMin()), plane.yMax());
            plane.move(guess, x, y);
            plane.extend("trail", x, y);
            chart.add("value", step, value(bowl, x, y));
        }

        t.note("Out of steps, and the ground here is still not flat");
        return new double[] {x, y};
    }

    public static void run(Json input, Tracer t) {
        Json shape = input.get("bowl");
        Bowl bowl = new Bowl(shape.get(0).asDouble(), shape.get(1).asDouble(), shape.get(2).asDouble(),
                shape.get(3).asDouble());
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(33, 33, (x, y) -> value(bowl, x, y), true);
        t.note("On this landscape lower is better: the aim is the bottom of the bowl");
        TracedPlot chart = t.plot("value", List.of("value"), "step", "value");
        double[] start = {input.get("start").get(0).asDouble(), input.get("start").get(1).asDouble()};
        gradientDescent(plane, chart, t, bowl, start, input.get("rate").asDouble(), input.get("tolerance").asDouble(),
                input.get("max_steps").asInt());
    }
}
