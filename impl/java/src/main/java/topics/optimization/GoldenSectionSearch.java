// Golden-section search: shrink a bracket around the minimum of a one-dimensional function, one new evaluation per step.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class GoldenSectionSearch {
    private GoldenSectionSearch() {}

    // 1/φ, where φ = (1 + √5) / 2 is the golden ratio. It is the one share of the bracket for
    // which the interior point that survives a step sits exactly where the next step needs it.
    private static final double INV_PHI = 0.6180339887498949;

    /** The polynomial c0 + c1·x + c2·x² + ..., evaluated from the highest power down (Horner's rule). */
    public static double value(double[] coefficients, double x) {
        double total = 0.0;
        for (int k = coefficients.length - 1; k >= 0; k--) {
            total = total * x + coefficients[k];
        }
        return total;
    }

    /** Shrink [a, b] until it is narrower than the tolerance. Return its midpoint. */
    public static double goldenSectionSearch(TracedPlane plane, TracedPlot chart, Tracer t, double[] coefficients,
            double a, double b, double tolerance, int maxSteps) {
        double baseline = plane.yMin();
        int left = plane.add(a, baseline, "a", "diamond");
        int right = plane.add(b, baseline, "b", "diamond");
        plane.path("bracket", List.of(new double[] {a, baseline}, new double[] {b, baseline}), false, "frontier");
        // Two interior points, each the golden share of the bracket in from one end.
        double c = b - INV_PHI * (b - a);
        double d = a + INV_PHI * (b - a);
        double fc = value(coefficients, c);
        double fd = value(coefficients, d);
        int innerC = plane.add(c, fc, "c", "dot");
        plane.probe(innerC);
        int innerD = plane.add(d, fd, "d", "dot");
        plane.probe(innerD);
        int evaluations = 2;
        t.set("evaluations", evaluations);
        chart.add("width", 0, b - a);

        for (int step = 1; step <= maxSteps; step++) {
            if (b - a < tolerance) {
                break;
            }
            t.set("step", step);
            plane.pair(innerC, innerD);
            if (fc < fd) {
                // The minimum cannot lie right of d: d becomes the new right end, c the new d.
                b = d;
                plane.move(right, b, baseline);
                d = c;
                fd = fc;
                plane.move(innerD, d, fd);
                c = b - INV_PHI * (b - a);
                fc = value(coefficients, c);
                plane.move(innerC, c, fc);
                plane.probe(innerC);
            } else {
                // The minimum cannot lie left of c: c becomes the new left end, d the new c.
                a = c;
                plane.move(left, a, baseline);
                c = d;
                fc = fd;
                plane.move(innerC, c, fc);
                d = a + INV_PHI * (b - a);
                fd = value(coefficients, d);
                plane.move(innerD, d, fd);
                plane.probe(innerD);
            }
            evaluations++;
            t.set("evaluations", evaluations);
            plane.path("bracket", List.of(new double[] {a, baseline}, new double[] {b, baseline}), false, "frontier");
            chart.add("width", step, b - a);
        }

        if (b - a >= tolerance) {
            t.note("Reached the steps limit, " + maxSteps);
        }
        double middle = (a + b) / 2.0;
        int answer = plane.add(middle, value(coefficients, middle), "minimum", "diamond");
        plane.mark(answer, "path");
        t.set("minimum at", middle);
        return middle;
    }

    public static void run(Json input, Tracer t) {
        List<Json> given = input.get("coefficients").asList();
        double[] coefficients = new double[given.size()];
        for (int k = 0; k < coefficients.length; k++) {
            coefficients[k] = given.get(k).asDouble();
        }
        TracedPlane plane = t.plane("function", input.get("plane"));
        double a = input.get("bracket").get(0).asDouble();
        double b = input.get("bracket").get(1).asDouble();
        // The curve itself, for the reader. The search sees only the values it asks for.
        int samples = 48;
        List<double[]> curve = new ArrayList<>();
        for (int k = 0; k <= samples; k++) {
            double x = a + (b - a) * k / samples;
            curve.add(new double[] {x, value(coefficients, x)});
        }
        plane.path("f(x)", curve, false, null);
        TracedPlot chart = t.plot("bracket", List.of("width"), "step", "width of the bracket");
        goldenSectionSearch(plane, chart, t, coefficients, a, b, input.get("tolerance").asDouble(),
                input.get("max_steps").asInt());
    }
}
