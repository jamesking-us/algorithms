// Graham scan: the convex hull of a set of points, by sorting them around a pivot and scanning.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class GrahamScan {
    private GrahamScan() {}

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

    /** The squared distance between two points: enough to tell which of two is nearer. */
    public static double distance2(TracedPlane plane, int a, int b) {
        double dx = plane.x(b) - plane.x(a);
        double dy = plane.y(b) - plane.y(a);
        return dx * dx + dy * dy;
    }

    /** The lowest point, and the leftmost of those if several are equally low. It is always a corner. */
    public static int lowest(TracedPlane plane, List<Integer> points) {
        int best = points.get(0);
        for (int p : points) {
            if (plane.y(p) < plane.y(best) || (plane.y(p) == plane.y(best) && plane.x(p) < plane.x(best))) {
                best = p;
            }
        }
        return best;
    }

    /**
     * Order two points by the direction in which the pivot sees them, counter-clockwise: negative when
     * a comes first. No angle is computed: a comes first exactly when pivot -> a -> b turns left.
     */
    public static int byAngle(TracedPlane plane, int pivot, int a, int b) {
        double turn = cross(plane, pivot, a, b);
        if (turn != 0) {
            return turn > 0 ? -1 : 1;
        }
        // The same direction: the nearer one first, so that the scan meets the farther one later.
        double near = distance2(plane, pivot, a);
        double far = distance2(plane, pivot, b);
        if (near != far) {
            return near < far ? -1 : 1;
        }
        return a - b;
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

    /** Return the corners of the convex hull, counter-clockwise from the lowest point. */
    public static List<Integer> grahamScan(TracedPlane plane, Tracer t, List<Integer> points) {
        int pivot = lowest(plane, points);
        plane.mark(pivot, "pivot");
        List<Integer> order = new ArrayList<>(List.of(pivot));
        for (int p : points) {
            if (p != pivot) {
                order.add(p);
            }
        }
        order.subList(1, order.size()).sort((a, b) -> byAngle(plane, pivot, a, b));
        plane.path("sorted order", corners(plane, order), true, null);

        List<Integer> hull = new ArrayList<>(List.of(pivot)); // a stack: the last element is the top
        plane.path("hull", corners(plane, hull), false, "active");
        for (int p : order.subList(1, order.size())) {
            // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
            while (hull.size() >= 2 && !turnsLeft(plane, t, hull.get(hull.size() - 2), hull.getLast(), p)) {
                plane.mark(hull.getLast(), "rejected");
                hull.removeLast();
                plane.path("hull", corners(plane, hull), false, "active");
            }
            hull.add(p);
            plane.extend("hull", plane.x(p), plane.y(p));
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
        grahamScan(plane, t, points);
    }
}
