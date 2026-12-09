// Bisection method: trap a root between two points where the function has opposite signs, then halve the gap.
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.OptionalDouble;

public final class BisectionMethod {
    private BisectionMethod() {}

    /** The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k. */
    public static double value(double[] coefficients, double x) {
        double total = 0.0;
        for (int k = coefficients.length - 1; k >= 0; k--) {
            total = total * x + coefficients[k];
        }
        return total;
    }

    /** Whether two nonzero numbers are both negative or both positive. Comparing signs, unlike p * q > 0, cannot underflow. */
    public static boolean sameSign(double p, double q) {
        return (p < 0.0) == (q < 0.0);
    }

    /** Return an x within tolerance of a root in [a, b], or nothing if f(a) and f(b) have the same sign. */
    public static OptionalDouble bisect(double[] coefficients, double a, double b, double tolerance, int maxSteps,
            TracedPlane plane, TracedPlot chart, Tracer t) {
        double fa = value(coefficients, a);
        double fb = value(coefficients, b);
        int left = plane.add(a, fa, "a", "dot");
        int right = plane.add(b, fb, "b", "dot");
        plane.path("bracket", List.of(new double[] {a, 0.0}, new double[] {b, 0.0}), false, "frontier");
        if (fa == 0.0) {
            plane.mark(left, "path");
            return OptionalDouble.of(a);
        }
        if (fb == 0.0) {
            plane.mark(right, "path");
            return OptionalDouble.of(b);
        }
        if (sameSign(fa, fb)) {
            plane.markAll(List.of(left, right), "rejected");
            t.note("f(a) and f(b) have the same sign, so nothing says a root lies between them: bisection cannot start");
            return OptionalDouble.empty();
        }

        int middle = -1;
        for (int step = 1; step <= maxSteps; step++) {
            double m = a + (b - a) / 2;
            double fm = value(coefficients, m);
            if (middle < 0) {
                middle = plane.add(m, fm, "m", "diamond");
            } else {
                plane.move(middle, m, fm);
            }
            plane.probe(middle);
            double error = (b - a) / 2; // the root lies in [a, b], so it is at most this far from m
            chart.add("error bound", step, Fmath.log(error) / Fmath.log(10.0));
            t.set("m", m);
            t.set("f(m)", fm);
            t.set("error bound", error);
            if (fm == 0.0 || error <= tolerance) {
                plane.mark(middle, "path");
                return OptionalDouble.of(m);
            }
            // The sign test: the root is in whichever half still has a change of sign.
            if (sameSign(fa, fm)) {
                plane.path("dropped half", List.of(new double[] {a, 0.0}, new double[] {m, 0.0}), false, "rejected");
                a = m;
                fa = fm;
                plane.move(left, a, fa);
            } else {
                plane.path("dropped half", List.of(new double[] {m, 0.0}, new double[] {b, 0.0}), false, "rejected");
                b = m;
                fb = fm;
                plane.move(right, b, fb);
            }
            plane.path("bracket", List.of(new double[] {a, 0.0}, new double[] {b, 0.0}), false, "frontier");
        }
        t.note("Out of steps after " + maxSteps + " halvings: the root is somewhere in the bracket");
        return OptionalDouble.of(a + (b - a) / 2);
    }

    public static void run(Json input, Tracer t) {
        List<Json> listed = input.get("coefficients").asList();
        double[] coefficients = new double[listed.size()];
        for (int k = 0; k < coefficients.length; k++) {
            coefficients[k] = listed.get(k).asDouble();
        }
        t.legend("frontier", "Bracket");
        TracedPlane plane = t.plane("curve", input.get("plane"));
        int samples = 48;
        List<double[]> curve = new ArrayList<>();
        for (int k = 0; k <= samples; k++) {
            double x = plane.xMin() + (plane.xMax() - plane.xMin()) * k / samples;
            curve.add(new double[] {x, value(coefficients, x)});
        }
        plane.path("curve", curve, false, null);
        plane.path("axis", List.of(new double[] {plane.xMin(), 0.0}, new double[] {plane.xMax(), 0.0}), false, null);
        TracedPlot chart = t.plot("error", List.of("error bound"), "step", "log10 error bound");
        bisect(coefficients, input.get("a").asDouble(), input.get("b").asDouble(), input.get("tolerance").asDouble(),
                input.get("max_steps").asInt(), plane, chart, t);
    }
}
