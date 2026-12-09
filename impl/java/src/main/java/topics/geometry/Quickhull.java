// Quickhull: the convex hull by divide and conquer, splitting at the point farthest from a line.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** Builds the hull as a counter-clockwise list of corners, inserting each new corner where it belongs. */
public final class Quickhull {
    private final TracedPlane plane;
    private final Tracer t;
    private final List<Integer> hull = new ArrayList<>();
    private int discarded;

    private Quickhull(TracedPlane plane, Tracer t) {
        this.plane = plane;
        this.t = t;
    }

    /** Point names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + i / 26;
    }

    /**
     * Twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line
     * from o through a, negative when it lies to the right, zero when the three points lie on one line.
     */
    public static double cross(TracedPlane plane, int o, int a, int b) {
        double ax = plane.x(a) - plane.x(o);
        double ay = plane.y(a) - plane.y(o);
        double bx = plane.x(b) - plane.x(o);
        double by = plane.y(b) - plane.y(o);
        return ax * by - ay * bx;
    }

    /** How far r lies in the direction from p to q, times the length of pq: a dot product. */
    private static double along(TracedPlane plane, int p, int q, int r) {
        return (plane.x(r) - plane.x(p)) * (plane.x(q) - plane.x(p)) + (plane.y(r) - plane.y(p)) * (plane.y(q) - plane.y(p));
    }

    /** The points strictly to the right of the line from p to q. */
    private static List<Integer> rightOf(TracedPlane plane, int p, int q, List<Integer> points) {
        List<Integer> right = new ArrayList<>();
        for (int r : points) {
            if (cross(plane, p, q, r) < 0) {
                right.add(r);
            }
        }
        return right;
    }

    /** Where the points are, for drawing a line through them. */
    private static List<double[]> corners(TracedPlane plane, List<Integer> points) {
        List<double[]> positions = new ArrayList<>();
        for (int p : points) {
            positions.add(new double[] {plane.x(p), plane.y(p)});
        }
        return positions;
    }

    /** Find the corners between p and q. {@code outside} holds the points right of p -> q, beyond the hull so far. */
    private void find(int p, int q, List<Integer> outside) {
        if (outside.isEmpty()) {
            return; // p -> q is an edge of the hull
        }
        t.enter("find", "p", name(p), "q", name(q));
        plane.path("dividing line", corners(plane, List.of(p, q)), false, "pivot");
        // The point farthest from the line. The cross product is its distance times |pq|, so no
        // square root is needed. On a tie, the one nearer p: a corner, not a point between two.
        int far = outside.get(0);
        for (int r : outside.subList(1, outside.size())) {
            plane.pair(far, r);
            double gain = cross(plane, q, p, r) - cross(plane, q, p, far);
            if (gain > 0 || (gain == 0 && along(plane, p, q, r) < along(plane, p, q, far))) {
                far = r;
            }
        }
        plane.mark(far, "done");
        hull.add(hull.indexOf(p) + 1, far);
        plane.path("hull", corners(plane, hull), true, "active");

        // Nothing inside the triangle p, far, q can be a corner. Everything else lies beyond one
        // of its two outer sides, and is searched from that side.
        plane.path("triangle", corners(plane, List.of(p, far, q)), true, "frontier");
        List<Integer> first = rightOf(plane, p, far, outside);
        List<Integer> second = rightOf(plane, far, q, outside);
        List<Integer> inside = new ArrayList<>();
        for (int r : outside) {
            if (r != far && !first.contains(r) && !second.contains(r)) {
                inside.add(r);
            }
        }
        if (!inside.isEmpty()) {
            plane.markAll(inside, "rejected");
            discarded += inside.size();
            t.set("discarded", discarded);
        }
        plane.path("triangle", List.of(), false, null);
        find(p, far, first);
        find(far, q, second);
        t.exit();
    }

    /** Return the corners of the convex hull, counter-clockwise from the leftmost point. The points must be distinct. */
    public static List<Integer> quickhull(TracedPlane plane, Tracer t, List<Integer> points) {
        // The leftmost and the rightmost point (the lowest and the highest on a tie) are corners.
        int a = points.get(0);
        int b = points.get(0);
        for (int p : points) {
            if (plane.x(p) < plane.x(a) || (plane.x(p) == plane.x(a) && plane.y(p) < plane.y(a))) {
                a = p;
            }
            if (plane.x(p) > plane.x(b) || (plane.x(p) == plane.x(b) && plane.y(p) > plane.y(b))) {
                b = p;
            }
        }
        Quickhull search = new Quickhull(plane, t);
        search.hull.add(a);
        plane.mark(a, "done");
        if (b != a) {
            search.hull.add(b);
            plane.mark(b, "done");
            plane.path("hull", corners(plane, search.hull), true, "active");
            // The line from a to b splits the rest: below it, then above it on the way back.
            List<Integer> below = rightOf(plane, a, b, points);
            List<Integer> above = rightOf(plane, b, a, points);
            List<Integer> between = new ArrayList<>();
            for (int r : points) {
                if (r != a && r != b && !below.contains(r) && !above.contains(r)) {
                    between.add(r);
                }
            }
            if (!between.isEmpty()) {
                plane.markAll(between, "rejected"); // on the line itself, between two corners
                search.discarded = between.size();
                t.set("discarded", search.discarded);
            }
            search.find(a, b, below);
            search.find(b, a, above);
            plane.path("dividing line", List.of(), false, null);
        }
        plane.path("hull", corners(plane, search.hull), true, "done");
        t.set("corners", search.hull.size());
        return search.hull;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        for (Json point : input.get("points").asList()) {
            points.add(plane.add(point.get(0).asDouble(), point.get(1).asDouble(), name(points.size()), "dot"));
        }
        quickhull(plane, t, points);
    }
}
