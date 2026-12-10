// Catmull-Rom spline: a smooth curve through every control point, built one segment at a time.
//
// The segment from P[i] to P[i+1] is a cubic that leaves P[i] along a tangent taken from its
// neighbours P[i-1] and P[i+1], and arrives at P[i+1] along a tangent taken from P[i] and P[i+2].
// How far apart the points are counted to be (the knot spacing, |P[i+1] - P[i]| to the power
// alpha) decides how much the curve overshoots: alpha 0 is uniform, 1/2 centripetal, 1 chordal.
package topics.geometry;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class CatmullRomSpline {
    private CatmullRomSpline() {}

    /** The colour of the curve drawn for each alpha in turn. */
    private static final String[] STATES = {"done", "path", "target"};

    /** The usual names of the three common choices of alpha. */
    public static String name(double alpha) {
        if (alpha == 0.0) {
            return "uniform";
        }
        if (alpha == 0.5) {
            return "centripetal";
        }
        if (alpha == 1.0) {
            return "chordal";
        }
        return "other";
    }

    /** |b - a| to the power alpha, as exp(alpha * log(|b - a|^2) / 2). Equal points count as 1 apart. */
    public static double knotGap(double ax, double ay, double bx, double by, double alpha) {
        double dx = bx - ax;
        double dy = by - ay;
        double d2 = dx * dx + dy * dy;
        if (d2 == 0.0) {
            return 1.0;
        }
        return Fmath.exp(alpha * Fmath.log(d2) / 2.0);
    }

    /**
     * The tangent at point i, scaled to a segment whose knot gap is `span`. It blends the chord into i
     * and the chord out of i, each divided by its knot gap. With equal gaps it is (P[i+1] - P[i-1]) / 2.
     */
    public static double[] tangent(List<Double> xs, List<Double> ys, List<Double> gaps, int i, double span) {
        double g0 = gaps.get(i - 1); // from i-1 to i
        double g1 = gaps.get(i); // from i to i+1
        double tx = (xs.get(i) - xs.get(i - 1)) / g0 - (xs.get(i + 1) - xs.get(i - 1)) / (g0 + g1)
                + (xs.get(i + 1) - xs.get(i)) / g1;
        double ty = (ys.get(i) - ys.get(i - 1)) / g0 - (ys.get(i + 1) - ys.get(i - 1)) / (g0 + g1)
                + (ys.get(i + 1) - ys.get(i)) / g1;
        return new double[] {tx * span, ty * span}; // per unit of the segment's own parameter, which runs from 0 to 1
    }

    /** The cubic that starts at p with slope m and ends at q with slope n, at s between 0 and 1. */
    public static double hermite(double p, double m, double q, double n, double s) {
        double s2 = s * s;
        double s3 = s2 * s;
        return (2.0 * s3 - 3.0 * s2 + 1.0) * p + (s3 - 2.0 * s2 + s) * m + (-2.0 * s3 + 3.0 * s2) * q + (s3 - s2) * n;
    }

    /** The control points steering segment `seg`: its two ends and their outer neighbours. */
    private static List<Integer> neighbourhood(List<Integer> control, int seg) {
        List<Integer> points = new ArrayList<>();
        for (int k = Math.max(seg - 1, 0); k < Math.min(seg + 3, control.size()); k++) {
            points.add(control.get(k));
        }
        return points;
    }

    /** Draw the spline through the control points, `steps` pieces per segment. Returns the points drawn. */
    public static List<double[]> catmullRom(TracedPlane plane, Tracer t, List<Integer> control, double alpha, int steps,
            String curve, String state) {
        int n = control.size();
        // One extra point at each end, the mirror image of the second point, so every segment has four.
        List<Double> xs = new ArrayList<>(List.of(2.0 * plane.x(control.get(0)) - plane.x(control.get(1))));
        List<Double> ys = new ArrayList<>(List.of(2.0 * plane.y(control.get(0)) - plane.y(control.get(1))));
        for (int p : control) {
            xs.add(plane.x(p));
            ys.add(plane.y(p));
        }
        xs.add(2.0 * plane.x(control.get(n - 1)) - plane.x(control.get(n - 2)));
        ys.add(2.0 * plane.y(control.get(n - 1)) - plane.y(control.get(n - 2)));
        List<Double> gaps = new ArrayList<>();
        for (int k = 0; k + 1 < xs.size(); k++) {
            gaps.add(knotGap(xs.get(k), ys.get(k), xs.get(k + 1), ys.get(k + 1), alpha));
        }

        List<double[]> drawn = new ArrayList<>();
        drawn.add(new double[] {xs.get(1), ys.get(1)});
        plane.path(curve, drawn, false, state);
        for (int seg = 0; seg < n - 1; seg++) {
            int a = seg + 1; // the segment runs from xs[a] to xs[a + 1]; xs[a - 1] and xs[a + 2] steer it
            t.set("segment", "P" + seg + " to P" + (seg + 1));
            plane.markAll(neighbourhood(control, seg), "frontier");
            plane.markAll(List.of(control.get(seg), control.get(seg + 1)), "active");
            double[] m = tangent(xs, ys, gaps, a, gaps.get(a));
            double[] e = tangent(xs, ys, gaps, a + 1, gaps.get(a));
            // A third of each tangent, drawn from its end of the segment: the handles of the same curve as a Bezier.
            plane.path("tangents", List.of(new double[] {xs.get(a) + m[0] / 3.0, ys.get(a) + m[1] / 3.0},
                    new double[] {xs.get(a), ys.get(a)}), false, "pivot");
            plane.path("arriving tangent", List.of(new double[] {xs.get(a + 1), ys.get(a + 1)},
                    new double[] {xs.get(a + 1) - e[0] / 3.0, ys.get(a + 1) - e[1] / 3.0}), false, "pivot");
            for (int k = 1; k <= steps; k++) {
                double s = (double) k / steps;
                double x = hermite(xs.get(a), m[0], xs.get(a + 1), e[0], s);
                double y = hermite(ys.get(a), m[1], ys.get(a + 1), e[1], s);
                drawn.add(new double[] {x, y});
                plane.extend(curve, x, y);
            }
            plane.markAll(neighbourhood(control, seg), "idle");
        }
        plane.path("tangents", List.of(), false, null);
        plane.path("arriving tangent", List.of(), false, null);
        return drawn;
    }

    public static void run(Json input, Tracer t) {
        t.legend("tree", "Control polygon");
        t.legend("active", "Ends of the segment");
        t.legend("frontier", "Neighbours that set the tangents");
        t.legend("pivot", "Tangent handles");
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Integer> control = new ArrayList<>();
        for (Json point : input.get("points").asList()) {
            control.add(plane.add(point.get(0).asDouble(), point.get(1).asDouble(), "P" + control.size(), "dot"));
        }
        List<double[]> polygon = new ArrayList<>();
        for (int p : control) {
            polygon.add(new double[] {plane.x(p), plane.y(p)});
        }
        plane.path("control polygon", polygon, false, "tree");
        List<Json> alphas = input.get("alphas").asList();
        for (int k = 0; k < alphas.size(); k++) {
            double alpha = alphas.get(k).asDouble();
            String state = STATES[k % STATES.length];
            t.legend(state, "Curve, " + name(alpha));
            t.set("alpha", alpha);
            t.note("The " + name(alpha) + " spline");
            catmullRom(plane, t, control, alpha, input.get("steps").asInt(), name(alpha) + " curve", state);
        }
    }
}
