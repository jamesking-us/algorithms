// Jarvis march (gift wrapping): the convex hull of a set of points, found one corner at a time.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class JarvisMarch {
    private JarvisMarch() {}

    /** Point names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + i / 26;
    }

    /**
     * Twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line from
     * o through a, negative when it lies to the right, zero when the three points lie on one line.
     */
    public static double cross(TracedPlane plane, int o, int a, int b) {
        double ax = plane.x(a) - plane.x(o);
        double ay = plane.y(a) - plane.y(o);
        double bx = plane.x(b) - plane.x(o);
        double by = plane.y(b) - plane.y(o);
        return ax * by - ay * bx;
    }

    /** The squared distance between two points: enough to tell which of two is farther. */
    public static double distance2(TracedPlane plane, int a, int b) {
        double dx = plane.x(b) - plane.x(a);
        double dy = plane.y(b) - plane.y(a);
        return dx * dx + dy * dy;
    }

    /** The leftmost point, and the lowest of those if several are equally far left. It is always a corner. */
    public static int leftmost(TracedPlane plane, List<Integer> points) {
        int best = points.get(0);
        for (int p : points) {
            if (plane.x(p) < plane.x(best) || (plane.x(p) == plane.x(best) && plane.y(p) < plane.y(best))) {
                best = p;
            }
        }
        return best;
    }

    /** The two ends of the segment from a to b, for drawing it. */
    private static List<double[]> edge(TracedPlane plane, int a, int b) {
        return List.of(new double[] {plane.x(a), plane.y(a)}, new double[] {plane.x(b), plane.y(b)});
    }

    /**
     * Return the corners of the convex hull, counter-clockwise from the leftmost point.
     * The points must be distinct.
     */
    public static List<Integer> jarvisMarch(TracedPlane plane, Tracer t, List<Integer> points) {
        int start = leftmost(plane, points);
        List<Integer> hull = new ArrayList<>(List.of(start));
        plane.mark(start, "done");
        plane.path("hull", List.of(new double[] {plane.x(start), plane.y(start)}), false, "done");
        int tests = 0;
        int current = start;
        while (points.size() > 1) {
            // Guess any other point, then let every point to the right of the guessed edge replace the guess.
            int candidate = points.get(0) != current ? points.get(0) : points.get(1);
            plane.path("candidate edge", edge(plane, current, candidate), false, "active");
            for (int q : points) {
                if (q == current || q == candidate) {
                    continue;
                }
                plane.pair(candidate, q);
                double turn = cross(plane, current, candidate, q);
                tests++;
                // On the same line the farther point wins: the nearer one is on the edge, not a corner.
                boolean farther = distance2(plane, current, q) > distance2(plane, current, candidate);
                if (turn < 0 || (turn == 0 && farther)) {
                    candidate = q;
                    plane.path("candidate edge", edge(plane, current, candidate), false, "active");
                }
            }
            // Nothing lies to the right of this edge, so it is an edge of the hull.
            t.set("turn tests", tests);
            plane.extend("hull", plane.x(candidate), plane.y(candidate));
            if (candidate == start) {
                break; // wrapped all the way round
            }
            hull.add(candidate);
            plane.mark(candidate, "done");
            current = candidate;
        }
        plane.path("candidate edge", List.of(), false, null);
        t.set("corners", hull.size());
        return hull;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        for (Json point : input.get("points").asList()) {
            points.add(plane.add(point.get(0).asDouble(), point.get(1).asDouble(), name(points.size()), "dot"));
        }
        jarvisMarch(plane, t, points);
    }
}
