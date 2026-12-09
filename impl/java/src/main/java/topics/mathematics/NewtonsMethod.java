// Newton's method: find where a curve crosses zero by following its tangent line, again and again.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.OptionalDouble;

public final class NewtonsMethod {
    private NewtonsMethod() {}

    /** The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k. */
    public static double value(double[] coefficients, double x) {
        double total = 0.0;
        for (int k = coefficients.length - 1; k >= 0; k--) {
            total = total * x + coefficients[k];
        }
        return total;
    }

    /** The derivative of the polynomial at x: the slope of its tangent line there. */
    public static double slope(double[] coefficients, double x) {
        double total = 0.0;
        for (int k = coefficients.length - 1; k >= 1; k--) {
            total = total * x + k * coefficients[k];
        }
        return total;
    }

    /** Return an x where the polynomial is within tolerance of zero, or nothing if the method does not get there. */
    public static OptionalDouble newton(double[] coefficients, double x, double tolerance, int maxSteps,
            TracedPlane plane, TracedPlot chart, Tracer t) {
        for (int step = 0; step <= maxSteps; step++) {
            double y = value(coefficients, x);
            int point = plane.add(x, y, "x" + step, "dot");
            chart.add("estimate", step, x);
            t.set("x", x);
            t.set("f(x)", y);
            if (Math.abs(y) <= tolerance) {
                plane.mark(point, "path");
                return OptionalDouble.of(x);
            }
            if (step == maxSteps) {
                break;
            }
            double m = slope(coefficients, x);
            if (m == 0.0) {
                t.note("The tangent here is flat. It never meets the axis, so there is no next estimate.");
                plane.mark(point, "rejected");
                return OptionalDouble.empty();
            }
            double nextX = x - y / m; // where the tangent line at (x, y) crosses the axis
            plane.path("tangent", List.of(new double[] {x, y}, new double[] {nextX, 0.0}), false, "active");
            x = nextX;
        }
        t.note("Still not at a root after " + maxSteps + " steps: give up");
        return OptionalDouble.empty();
    }

    public static void run(Json input, Tracer t) {
        List<Json> listed = input.get("coefficients").asList();
        double[] coefficients = new double[listed.size()];
        for (int k = 0; k < coefficients.length; k++) {
            coefficients[k] = listed.get(k).asDouble();
        }
        TracedPlane plane = t.plane("curve", input.get("plane"));
        int samples = 48;
        List<double[]> curve = new ArrayList<>();
        for (int k = 0; k <= samples; k++) {
            double x = plane.xMin() + (plane.xMax() - plane.xMin()) * k / samples;
            curve.add(new double[] {x, value(coefficients, x)});
        }
        plane.path("curve", curve, false, null);
        plane.path("axis", List.of(new double[] {plane.xMin(), 0.0}, new double[] {plane.xMax(), 0.0}), false, null);
        TracedPlot chart = t.plot("estimates", List.of("estimate"), "step", "x");
        newton(coefficients, input.get("start").asDouble(), input.get("tolerance").asDouble(),
                input.get("max_steps").asInt(), plane, chart, t);
    }
}
