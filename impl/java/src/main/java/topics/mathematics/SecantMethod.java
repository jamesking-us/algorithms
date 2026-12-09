// Secant method: find a root by following the line through the last two estimates to where it crosses zero.
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.OptionalDouble;

public final class SecantMethod {
    private SecantMethod() {}

    /** The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k. */
    public static double value(double[] coefficients, double x) {
        double total = 0.0;
        for (int k = coefficients.length - 1; k >= 0; k--) {
            total = total * x + coefficients[k];
        }
        return total;
    }

    /** log10 |y|, the size of f(x) as a power of ten: -6 means f(x) is about 0.000001. Zero counts as 1e-16. */
    public static double digits(double y) {
        return Fmath.log(Math.max(Math.abs(y), 1e-16)) / Fmath.log(10.0);
    }

    /** Return an x where the polynomial is within tolerance of zero, or nothing if the method does not get there. */
    public static OptionalDouble secant(double[] coefficients, double x0, double x1, double tolerance, int maxSteps,
            TracedPlane plane, TracedPlot chart, Tracer t) {
        double f0 = value(coefficients, x0);
        double f1 = value(coefficients, x1);
        int older = plane.add(x0, f0, "x0", "dot");
        int newer = plane.add(x1, f1, "x1", "dot");
        chart.add("secant", 1, digits(f0));
        chart.add("secant", 2, digits(f1));
        for (int step = 2; step < maxSteps + 2; step++) {
            if (Math.abs(f1) <= tolerance) {
                plane.mark(newer, "path");
                return OptionalDouble.of(x1);
            }
            if (f1 == f0) {
                t.note("The last two points are level: the line through them never meets the axis");
                plane.markAll(List.of(older, newer), "rejected");
                return OptionalDouble.empty();
            }
            double x2 = x1 - f1 * (x1 - x0) / (f1 - f0); // where the line through (x0, f0) and (x1, f1) crosses the axis
            if (Math.abs(x2) > 1e6) {
                t.note("The line through the last two points is nearly level and sends the next estimate far away: give up");
                return OptionalDouble.empty();
            }
            plane.path("secant", List.of(new double[] {x0, f0}, new double[] {x1, f1}, new double[] {x2, 0.0}), false,
                    "active");
            double f2 = value(coefficients, x2);
            plane.mark(older, "visited");
            older = newer;
            newer = plane.add(x2, f2, "x" + step, "dot");
            chart.add("secant", step + 1, digits(f2));
            t.set("x", x2);
            t.set("f(x)", f2);
            x0 = x1;
            f0 = f1;
            x1 = x2;
            f1 = f2;
        }
        if (Math.abs(f1) <= tolerance) {
            plane.mark(newer, "path");
            return OptionalDouble.of(x1);
        }
        t.note("Still not at a root after " + maxSteps + " steps: give up");
        return OptionalDouble.empty();
    }

    /** Bisection on the same function, for comparison: only how close each midpoint is to a root is drawn. */
    public static OptionalDouble bisection(double[] coefficients, double a, double b, double tolerance, int maxSteps,
            TracedPlot chart) {
        double fa = value(coefficients, a);
        double fb = value(coefficients, b);
        chart.add("bisection", 1, digits(fa));
        chart.add("bisection", 2, digits(fb));
        for (int step = 1; step <= maxSteps; step++) {
            double m = a + (b - a) / 2;
            double fm = value(coefficients, m);
            chart.add("bisection", step + 2, digits(fm));
            if (Math.abs(fm) <= tolerance) {
                return OptionalDouble.of(m);
            }
            if ((fa < 0.0) == (fm < 0.0)) {
                a = m;
                fa = fm;
            } else {
                b = m;
            }
        }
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
        TracedPlot chart = t.plot("accuracy", List.of("secant", "bisection"), "evaluations of f", "log10 |f(x)|");
        double x0 = input.get("x0").asDouble();
        double x1 = input.get("x1").asDouble();
        double tolerance = input.get("tolerance").asDouble();
        secant(coefficients, x0, x1, tolerance, input.get("max_steps").asInt(), plane, chart, t);
        double f0 = value(coefficients, x0);
        double f1 = value(coefficients, x1);
        if (f0 != 0.0 && f1 != 0.0 && (f0 < 0.0) != (f1 < 0.0)) {
            t.note("For comparison, bisection on the same function, starting from the same two points");
            bisection(coefficients, x0, x1, tolerance, input.get("bisection_steps").asInt(), chart);
        } else {
            t.note("f has the same sign at both starting points, so bisection could not even start from them");
        }
    }
}
