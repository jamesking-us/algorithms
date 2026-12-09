// Power iteration: multiply a vector by a matrix again and again, rescaling it to length 1, and it turns towards
// the direction the matrix stretches most: the eigenvector of the eigenvalue largest in size.
//
// Write the start as a mix of eigenvectors. Each multiplication scales every part by its eigenvalue, so
// after k steps the part along the dominant eigenvector has grown by its eigenvalue to the power k, more
// than any other. The Rayleigh quotient v · Av of the unit vector v then estimates that eigenvalue.
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.OptionalDouble;

public final class PowerIteration {
    private PowerIteration() {}

    /**
     * Return the dominant eigenvalue of the 2×2 matrix, or nothing if the vector has not settled after maxSteps.
     * The vector has settled when a step turns it by less than tolerance (allowing it to flip, which a
     * negative eigenvalue does at every step).
     */
    public static OptionalDouble powerIteration(TracedGrid matrix, double vx, double vy, double tolerance, int maxSteps,
            TracedPlane plane, TracedPlot chart, Tracer t) {
        double a = matrix.getReal(0, 0);
        double b = matrix.getReal(0, 1);
        double c = matrix.getReal(1, 0);
        double d = matrix.getReal(1, 1);
        double length = Math.sqrt(vx * vx + vy * vy);
        vx /= length;
        vy /= length;
        int point = plane.add(vx, vy, "v0", "dot");
        plane.path("vector v", List.of(new double[] {0.0, 0.0}, new double[] {vx, vy}), false, "active");
        for (int step = 1; step <= maxSteps; step++) {
            double wx = a * vx + b * vy;
            double wy = c * vx + d * vy;
            plane.path("image A v", List.of(new double[] {0.0, 0.0}, new double[] {wx, wy}), false, "frontier");
            double rayleigh = vx * wx + vy * wy; // v · Av, with v of length 1
            chart.add("Rayleigh quotient", step, rayleigh);
            t.set("Rayleigh quotient", rayleigh);
            length = Math.sqrt(wx * wx + wy * wy);
            if (length == 0.0) {
                t.note("A v is zero: v lies along an eigenvector whose eigenvalue is 0, and there is nothing to rescale");
                return OptionalDouble.empty();
            }
            wx /= length;
            wy /= length;
            // How far v turned: the smaller of |w − v|² and |w + v|², so that a flip to −v counts as no turn.
            double minus = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy);
            double plus = (wx + vx) * (wx + vx) + (wy + vy) * (wy + vy);
            double turned = Math.min(minus, plus);
            vx = wx;
            vy = wy;
            plane.mark(point, "visited");
            point = plane.add(vx, vy, "v" + step, "dot");
            plane.path("vector v", List.of(new double[] {0.0, 0.0}, new double[] {vx, vy}), false, "active");
            if (turned <= tolerance * tolerance) {
                plane.path("image A v", List.of(), false, null);
                plane.mark(point, "path");
                return OptionalDouble.of(rayleigh);
            }
        }
        t.note("After " + maxSteps + " steps v is still turning: no single direction has taken over");
        return OptionalDouble.empty();
    }

    /** Points around the circle of radius 1, where every rescaled vector ends. */
    public static List<double[]> unitCircle(int segments) {
        List<double[]> circle = new ArrayList<>();
        for (int k = 0; k < segments; k++) {
            double angle = 2.0 * Fmath.PI * k / segments;
            circle.add(new double[] {Fmath.cos(angle), Fmath.sin(angle)});
        }
        return circle;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Vector v");
        t.legend("frontier", "Image A v");
        TracedPlane plane = t.plane("vectors", input.get("plane"));
        plane.path("unit circle", unitCircle(48), true, null);
        List<String> rows = new ArrayList<>();
        for (Json row : input.get("matrix").asList()) {
            rows.add("[" + row.get(0).asDouble() + ", " + row.get(1).asDouble() + "]");
        }
        TracedGrid matrix = t.grid("A", Json.parse("{\"values\": [" + String.join(", ", rows)
                + "], \"row_labels\": [\"1\", \"2\"], \"col_labels\": [\"1\", \"2\"]}"));
        TracedPlot chart = t.plot("estimates", List.of("Rayleigh quotient", "dominant eigenvalue"), "step", "estimate");
        int maxSteps = input.get("max_steps").asInt();
        if (input.has("eigenvalue")) { // the answer, when known, drawn as a level line to compare against
            chart.add("dominant eigenvalue", 1, input.get("eigenvalue").asDouble());
            chart.add("dominant eigenvalue", maxSteps, input.get("eigenvalue").asDouble());
        }
        Json start = input.get("start");
        powerIteration(matrix, start.get(0).asDouble(), start.get(1).asDouble(), input.get("tolerance").asDouble(),
                maxSteps, plane, chart, t);
    }
}
