// Andrew's monotone chain: the convex hull from points sorted by x, as a lower and an upper chain.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public final class MonotoneChain {
    private MonotoneChain() {}

    /** Point names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + i / 26;
    }

    /**
     * Twice the signed area of the triangle o, a, b. Positive when the walk o -> a -> b turns left
     * (counter-clockwise), negative when it turns right, zero when the three points lie on one line.
     */
    public static double cross(TracedPlane plane, int o, int a, int b) {
        double ax = plane.x(a) - plane.x(o);
        double ay = plane.y(a) - plane.y(o);
        double bx = plane.x(b) - plane.x(o);
        double by = plane.y(b) - plane.y(o);
        return ax * by - ay * bx;
    }

    /** The turn test: does the walk a -> b -> c turn left at b? */
    private static boolean turnsLeft(TracedPlane plane, Tracer t, int a, int b, int c) {
        plane.pair(b, c);
        double turn = cross(plane, a, b, c);
        t.set("turn", turn > 0 ? "left" : turn < 0 ? "right" : "straight");
        return turn > 0;
    }

    /** Where the points are, for drawing a line through them. */
    private static List<double[]> corners(TracedPlane plane, List<Integer> points) {
        List<double[]> positions = new ArrayList<>();
        for (int p : points) {
            positions.add(new double[] {plane.x(p), plane.y(p)});
        }
        return positions;
    }

    /**
     * Walk the points in the given order, keeping only left turns: one half of the hull. A point popped
     * here is ruled out, unless it is in {@code kept}, the half found before.
     */
    private static List<Integer> chain(TracedPlane plane, Tracer t, List<Integer> order, String label, List<Integer> kept) {
        List<Integer> hull = new ArrayList<>(); // a stack: the last element is the top
        for (int p : order) {
            // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
            while (hull.size() >= 2 && !turnsLeft(plane, t, hull.get(hull.size() - 2), hull.getLast(), p)) {
                if (!kept.contains(hull.getLast())) {
                    plane.mark(hull.getLast(), "rejected");
                }
                hull.removeLast();
                plane.path(label, corners(plane, hull), false, "active");
            }
            hull.add(p);
            if (hull.size() == 1) {
                plane.path(label, corners(plane, hull), false, "active");
            } else {
                plane.extend(label, plane.x(p), plane.y(p));
            }
        }
        plane.path(label, corners(plane, hull), false, "done");
        return hull;
    }

    /** Return the corners of the convex hull, counter-clockwise from the leftmost point. The points must be distinct. */
    public static List<Integer> monotoneChain(TracedPlane plane, Tracer t, List<Integer> points) {
        // Left to right, and bottom to top where x is the same. Every point has its own place.
        List<Integer> order = new ArrayList<>(points);
        order.sort(Comparator.<Integer>comparingDouble(plane::x).thenComparingDouble(plane::y).thenComparingInt(p -> p));
        plane.path("sorted order", corners(plane, order), false, null);
        List<Integer> hull;
        if (order.size() <= 1) {
            hull = order;
        } else {
            // The lower hull, left to right; then the upper hull, right to left.
            List<Integer> lower = chain(plane, t, order, "lower hull", List.of());
            plane.markAll(lower, "done");
            // Points ruled out below may still be corners of the upper hull.
            List<Integer> leftOut = new ArrayList<>();
            for (int p : order) {
                if (!lower.contains(p)) {
                    leftOut.add(p);
                }
            }
            if (!leftOut.isEmpty()) {
                plane.markAll(leftOut, "idle");
            }
            List<Integer> upper = chain(plane, t, order.reversed(), "upper hull", lower);
            plane.markAll(upper, "done");
            // Each chain ends where the other starts: drop the repeats.
            hull = new ArrayList<>(lower.subList(0, lower.size() - 1));
            hull.addAll(upper.subList(0, upper.size() - 1));
            plane.path("lower hull", List.of(), false, null);
            plane.path("upper hull", List.of(), false, null);
        }
        plane.path("sorted order", List.of(), false, null);
        plane.path("hull", corners(plane, hull), true, "done");
        t.set("corners", hull.size());
        return hull;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        for (Json point : input.get("points").asList()) {
            points.add(plane.add(point.get(0).asDouble(), point.get(1).asDouble(), name(points.size()), "dot"));
        }
        monotoneChain(plane, t, points);
    }
}
