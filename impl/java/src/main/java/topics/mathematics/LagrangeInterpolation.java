// Lagrange interpolation: the one polynomial of lowest degree through a set of points, built as a sum of basis polynomials.
//
// The basis polynomial L_i is 1 at the i-th point's x and 0 at every other point's x. Scaled by y_i, it
// passes through point i and vanishes at the others, so adding the scaled basis polynomials of all the
// points gives a curve through every one of them.
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LagrangeInterpolation {
    private LagrangeInterpolation() {}

    /** L_i(x): the product over every other node j of (x − x_j) / (x_i − x_j). */
    public static double basis(List<Double> xs, int i, double x) {
        double product = 1.0;
        for (int j = 0; j < xs.size(); j++) {
            if (j != i) {
                product *= (x - xs.get(j)) / (xs.get(i) - xs.get(j));
            }
        }
        return product;
    }

    /** Return the interpolating polynomial at each sample x, drawing it as the terms y_i · L_i are added. */
    public static double[] interpolate(List<Double> xs, List<Double> ys, List<Double> samples, TracedPlane plane,
            List<Integer> nodes) {
        double[] total = new double[samples.size()];
        for (int i = 0; i < xs.size(); i++) {
            plane.mark(nodes.get(i), "active");
            List<double[]> term = new ArrayList<>();
            for (int k = 0; k < samples.size(); k++) {
                double height = ys.get(i) * basis(xs, i, samples.get(k));
                term.add(new double[] {samples.get(k), height});
                total[k] += height;
            }
            plane.path("newest term", term, false, "frontier");
            List<double[]> sum = new ArrayList<>();
            for (int k = 0; k < samples.size(); k++) {
                sum.add(new double[] {samples.get(k), total[k]});
            }
            plane.path("interpolant", sum, false, "path");
            plane.mark(nodes.get(i), "done");
        }
        plane.path("newest term", List.of(), false, null);
        return total;
    }

    /** Runge's function 1 / (1 + 25x²): smooth, yet hard to interpolate at equally spaced points. */
    public static double runge(double x) {
        return 1.0 / (1.0 + 25.0 * x * x);
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "The newest term");
        t.legend("path", "Interpolant");
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Double> xs = new ArrayList<>();
        List<Double> ys = new ArrayList<>();
        boolean given = input.has("points");
        if (given) {
            for (Json point : input.get("points").asList()) {
                xs.add(point.get(0).asDouble());
                ys.add(point.get(1).asDouble());
            }
        } else {
            // Samples of Runge's function at n nodes on [-1, 1], equally spaced or at Chebyshev points.
            int n = input.get("nodes").asInt();
            for (int k = 0; k < n; k++) {
                double x;
                if (input.get("spacing").asString().equals("chebyshev")) {
                    x = -Fmath.cos((2 * k + 1) * Fmath.PI / (2 * n)); // crowded towards the ends
                } else {
                    x = -1.0 + 2.0 * k / (n - 1);
                }
                xs.add(x);
                ys.add(runge(x));
            }
        }
        int count = 80;
        List<Double> samples = new ArrayList<>();
        for (int k = 0; k <= count; k++) {
            samples.add(plane.xMin() + (plane.xMax() - plane.xMin()) * k / count);
        }
        if (!given) {
            List<double[]> function = new ArrayList<>();
            for (double x : samples) {
                function.add(new double[] {x, runge(x)});
            }
            plane.path("Runge's function", function, false, null);
        }
        List<Integer> nodes = new ArrayList<>();
        for (int i = 0; i < xs.size(); i++) {
            nodes.add(plane.add(xs.get(i), ys.get(i), "P" + i, "dot"));
        }
        double[] curve = interpolate(xs, ys, samples, plane, nodes);
        t.set("degree", xs.size() - 1);
        if (!given) {
            double worst = 0.0; // how far the interpolant strays from the function between -1 and 1
            for (int k = 0; k < samples.size(); k++) {
                if (-1.0 <= samples.get(k) && samples.get(k) <= 1.0) {
                    worst = Math.max(worst, Math.abs(curve[k] - runge(samples.get(k))));
                }
            }
            t.set("largest error", worst);
        }
    }
}
