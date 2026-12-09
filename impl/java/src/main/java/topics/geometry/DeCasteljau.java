// De Casteljau's algorithm: a point of a Bezier curve by repeated linear interpolation.
//
// For a parameter t between 0 and 1, replace each pair of neighbouring control points by the
// point a fraction t of the way from the first to the second. That leaves one point fewer. Do it
// again with the new points, and again, until one point is left: it is the curve's point at t.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class DeCasteljau {
    private DeCasteljau() {}

    /** The colour of each level of the construction. */
    private static final String[] LEVELS = {"frontier", "active", "pivot", "visited", "target"};

    /** The name of each level's points: Q0, Q1, ... then R0, R1, ...; the last point is B. */
    private static final String LETTERS = "QRSTUVWXYZ";

    /** The number a fraction t of the way from a to b. */
    public static double lerp(double a, double b, double t) {
        return (1 - t) * a + t * b;
    }

    private static List<double[]> positions(TracedPlane plane, List<Integer> points) {
        List<double[]> out = new ArrayList<>();
        for (int p : points) {
            out.add(new double[] {plane.x(p), plane.y(p)});
        }
        return out;
    }

    /** The curve's point at t, drawing the construction: each level of interpolated points and the lines through them. */
    public static double[] deCasteljau(TracedPlane plane, double tValue, List<Integer> control) {
        List<Integer> level = control;
        List<Integer> made = new ArrayList<>();
        int depth = 0;
        while (level.size() > 1) {
            depth++;
            List<Integer> below = new ArrayList<>();
            for (int i = 0; i + 1 < level.size(); i++) {
                plane.pair(level.get(i), level.get(i + 1));
                double x = lerp(plane.x(level.get(i)), plane.x(level.get(i + 1)), tValue);
                double y = lerp(plane.y(level.get(i)), plane.y(level.get(i + 1)), tValue);
                if (level.size() == 2) {
                    below.add(plane.add(x, y, "B", "diamond"));
                } else {
                    below.add(plane.add(x, y, "" + LETTERS.charAt((depth - 1) % LETTERS.length()) + i, "dot"));
                }
            }
            made.addAll(below);
            if (below.size() > 1) {
                String state = LEVELS[(depth - 1) % LEVELS.length];
                plane.markAll(below, state);
                plane.path("level " + depth, positions(plane, below), false, state);
            }
            level = below;
        }
        int point = level.get(0);
        plane.mark(point, "path");
        double x = plane.x(point);
        double y = plane.y(point);
        // Clear the construction away before the next t.
        plane.removeAll(made);
        for (int d = 1; d < depth; d++) {
            plane.path("level " + d, List.of(), false, null);
        }
        return new double[] {x, y};
    }

    /** The curve at t = 0, 1/steps, 2/steps, ..., 1. */
    public static List<double[]> traceCurve(TracedPlane plane, Tracer t, List<Integer> control, int steps) {
        List<double[]> curve = new ArrayList<>();
        for (int k = 0; k <= steps; k++) {
            double tValue = (double) k / steps;
            t.set("t", tValue);
            double[] point = deCasteljau(plane, tValue, control);
            curve.add(point);
            if (k == 0) {
                plane.path("curve", curve, false, "done");
            } else {
                plane.extend("curve", point[0], point[1]);
            }
        }
        return curve;
    }

    public static void run(Json input, Tracer t) {
        t.legend("tree", "Control polygon");
        t.legend("frontier", "Level 1");
        t.legend("active", "Level 2");
        t.legend("pivot", "Level 3");
        t.legend("visited", "Level 4");
        t.legend("path", "Point on the curve");
        t.legend("done", "Curve");
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Integer> control = new ArrayList<>();
        for (Json point : input.get("points").asList()) {
            control.add(plane.add(point.get(0).asDouble(), point.get(1).asDouble(), "P" + control.size(), "dot"));
        }
        plane.path("control polygon", positions(plane, control), false, "tree");
        traceCurve(plane, t, control, input.get("steps").asInt());
    }
}
