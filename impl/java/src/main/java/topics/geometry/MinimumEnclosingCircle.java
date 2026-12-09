// Welzl's algorithm: the smallest circle around a set of points, in expected linear time.
//
// The points are shuffled, then added one at a time. A point outside the circle so far must lie on
// the new circle, which is found by the same method with that point held on the boundary. Every
// decision is exact: coordinates are whole numbers, and "inside the circle" is the sign of an
// integer determinant. The centre and radius are fractions, turned into floating point only to be
// drawn.
package topics.geometry;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * The circle is kept as the one, two or three points that lie on it. One point: a circle of radius
 * zero. Two: the circle with them at the ends of a diameter. Three: the circle through all of them.
 */
public final class MinimumEnclosingCircle {
    private static final int STEPS = 48; // corners of the polygon drawn for a circle
    private static final double TURN = 6.283185307179586 / STEPS;

    private final TracedPlane plane;
    private final Tracer t;
    private final long[] xs;
    private final long[] ys;
    private List<Integer> boundary = new ArrayList<>();
    private boolean shown; // is a circle on screen?

    private MinimumEnclosingCircle(TracedPlane plane, Tracer t, long[] xs, long[] ys) {
        this.plane = plane;
        this.t = t;
        this.xs = xs;
        this.ys = ys;
    }

    /** A circle around (cx, cy) through (px, py), as a polygon: no square root is needed. */
    private static List<double[]> circle(double cx, double cy, double px, double py) {
        double dx = px - cx;
        double dy = py - cy;
        List<double[]> corners = new ArrayList<>();
        for (int k = 0; k < STEPS; k++) {
            double c = Fmath.cos(k * TURN);
            double s = Fmath.sin(k * TURN);
            corners.add(new double[] {cx + (dx * c - dy * s), cy + (dx * s + dy * c)});
        }
        return corners;
    }

    /** The squared distance between two points. */
    private long distance2(int a, int b) {
        long dx = xs[b] - xs[a];
        long dy = ys[b] - ys[a];
        return dx * dx + dy * dy;
    }

    /** Positive when a, b, c run counter-clockwise, negative when clockwise. */
    private long orientation(int a, int b, int c) {
        return (xs[b] - xs[a]) * (ys[c] - ys[a]) - (ys[b] - ys[a]) * (xs[c] - xs[a]);
    }

    /**
     * Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
     * The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
     */
    private long inCircle(int a, int b, int c, int d) {
        long adx = xs[a] - xs[d];
        long ady = ys[a] - ys[d];
        long bdx = xs[b] - xs[d];
        long bdy = ys[b] - ys[d];
        long cdx = xs[c] - xs[d];
        long cdy = ys[c] - ys[d];
        long ad = adx * adx + ady * ady;
        long bd = bdx * bdx + bdy * bdy;
        long cd = cdx * cdx + cdy * cdy;
        return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy);
    }

    /** Is p inside the circle, or on it? */
    private boolean contains(int p) {
        if (boundary.size() == 1) {
            int only = boundary.get(0);
            return xs[p] == xs[only] && ys[p] == ys[only];
        }
        if (boundary.size() == 2) {
            // Inside the circle on the diameter ab exactly when a and b are seen at a right angle or more.
            int first = boundary.get(0);
            int second = boundary.get(1);
            return (xs[p] - xs[first]) * (xs[p] - xs[second]) + (ys[p] - ys[first]) * (ys[p] - ys[second]) <= 0;
        }
        int a = boundary.get(0);
        int b = boundary.get(1);
        int c = boundary.get(2);
        long side = inCircle(a, b, c, p);
        return orientation(a, b, c) > 0 ? side >= 0 : side <= 0;
    }

    /** Test one point, and show the answer. */
    private boolean test(int p) {
        plane.probe(p);
        boolean inside = contains(p);
        t.set("test", (p + 1) + (inside ? " is inside" : " is outside"));
        return inside;
    }

    /** Show the circle through the boundary points, and its squared radius. */
    private void draw(String state) {
        int a = boundary.get(0);
        if (boundary.size() == 1) {
            if (shown) {
                plane.path("circle", List.of(), false, null); // it shrinks to the single point
                shown = false;
            }
            t.set("radius²", 0);
            return;
        }
        double cx;
        double cy;
        double radius2;
        if (boundary.size() == 2) {
            int b = boundary.get(1);
            cx = (double) (xs[a] + xs[b]) / 2;
            cy = (double) (ys[a] + ys[b]) / 2;
            radius2 = (double) distance2(a, b) / 4;
        } else {
            int b = boundary.get(1);
            int c = boundary.get(2);
            // The circumcentre: two exact fractions, one division each.
            long d = 2 * (xs[a] * (ys[b] - ys[c]) + xs[b] * (ys[c] - ys[a]) + xs[c] * (ys[a] - ys[b]));
            long a2 = xs[a] * xs[a] + ys[a] * ys[a];
            long b2 = xs[b] * xs[b] + ys[b] * ys[b];
            long c2 = xs[c] * xs[c] + ys[c] * ys[c];
            long ux = a2 * (ys[b] - ys[c]) + b2 * (ys[c] - ys[a]) + c2 * (ys[a] - ys[b]);
            long uy = a2 * (xs[c] - xs[b]) + b2 * (xs[a] - xs[c]) + c2 * (xs[b] - xs[a]);
            cx = (double) ux / d;
            cy = (double) uy / d;
            // The radius is |ab| |bc| |ca| / d, so its square is one exact fraction too.
            long product = distance2(a, b) * distance2(b, c) * distance2(c, a);
            radius2 = (double) product / (d * d);
        }
        plane.path("circle", circle(cx, cy, xs[a], ys[a]), true, state);
        shown = true;
        t.set("radius²", radius2);
    }

    /** Return the one, two or three of the points 0 .. n-1 that lie on their smallest circle. */
    private List<Integer> solve(int n) {
        boundary = List.of(0);
        draw("active");
        plane.mark(0, "visited");
        for (int i = 1; i < n; i++) {
            if (!test(i)) {
                // i is outside the smallest circle of the points before it, so it lies on the
                // smallest circle of them all. Start again with i held on the boundary.
                plane.mark(i, "pivot");
                boundary = List.of(i);
                draw("active");
                for (int j = 0; j < i; j++) {
                    if (!test(j)) {
                        // Now i and j are both on the boundary.
                        plane.mark(j, "pivot");
                        boundary = List.of(i, j);
                        draw("active");
                        for (int k = 0; k < j; k++) {
                            if (!test(k)) {
                                // Three points fix the circle.
                                boundary = List.of(i, j, k);
                                draw("active");
                            }
                        }
                        plane.mark(j, "visited");
                    }
                }
            }
            plane.mark(i, "visited");
        }
        draw("done");
        return boundary;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Held on the circle");
        t.legend("visited", "Added");
        // Shuffle first, then number the points in the order they will be added.
        List<Json> points = input.get("points").asList();
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            order.add(i);
        }
        new Prng(input.get("seed").asLong()).shuffle(order);
        TracedPlane plane = t.plane("plane", input.get("plane"));
        long[] xs = new long[order.size()];
        long[] ys = new long[order.size()];
        for (int k = 0; k < order.size(); k++) {
            Json point = points.get(order.get(k));
            xs[k] = point.get(0).asLong();
            ys[k] = point.get(1).asLong();
            plane.add(xs[k], ys[k], String.valueOf(k + 1), "dot");
        }
        t.note("The points are shuffled, and numbered in the order they are added");
        List<Integer> boundary = new MinimumEnclosingCircle(plane, t, xs, ys).solve(xs.length);
        plane.markAll(boundary, "path");
    }
}
