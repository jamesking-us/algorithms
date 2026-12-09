// Rotating calipers: the diameter of a convex polygon, from its antipodal pairs of corners.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** Finds the two corners of a convex polygon that are farthest apart. */
public final class RotatingCalipers {
    private static final double REACH = 64; // how many edge lengths a caliper line runs each way: far past the picture

    private final TracedPlane plane;
    private final Tracer t;
    private double best = -1; // the largest squared distance measured so far
    private int[] pair = {-1, -1};
    private int measured;

    private RotatingCalipers(TracedPlane plane, Tracer t) {
        this.plane = plane;
        this.t = t;
    }

    /** Point names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + i / 26;
    }

    /**
     * Twice the signed area of the triangle o, a, b: positive when b is left of the line o -> a.
     * For a fixed o and a it grows with b's distance from that line, so it compares distances
     * without a square root.
     */
    private double cross(int o, int a, int b) {
        double ax = plane.x(a) - plane.x(o);
        double ay = plane.y(a) - plane.y(o);
        double bx = plane.x(b) - plane.x(o);
        double by = plane.y(b) - plane.y(o);
        return ax * by - ay * bx;
    }

    /** The squared distance between two points: enough to tell which of two is farther. */
    private double distance2(int a, int b) {
        double dx = plane.x(b) - plane.x(a);
        double dy = plane.y(b) - plane.y(a);
        return dx * dx + dy * dy;
    }

    /** Measure one antipodal pair, and remember it if it is the farthest so far. */
    private void measure(int a, int b) {
        plane.pair(a, b);
        double squared = distance2(a, b);
        measured++;
        t.set("pairs measured", measured);
        if (squared > best) {
            best = squared;
            pair = new int[] {a, b};
            plane.path("farthest pair", List.of(new double[] {plane.x(a), plane.y(a)}, new double[] {plane.x(b), plane.y(b)}), false, "path");
            t.set("best d²", squared);
        }
    }

    /** Draw a line through point {@code through}, parallel to the edge from i to j. */
    private void caliper(String label, int through, int i, int j) {
        double dx = plane.x(j) - plane.x(i);
        double dy = plane.y(j) - plane.y(i);
        double x = plane.x(through);
        double y = plane.y(through);
        plane.path(label, List.of(new double[] {x - REACH * dx, y - REACH * dy}, new double[] {x + REACH * dx, y + REACH * dy}), false, "pivot");
    }

    /** The corners 0 .. n-1 must be in counter-clockwise order, with no three on one line. */
    private int[] diameter(int n) {
        if (n == 2) {
            measure(0, 1);
        }
        if (n <= 2) {
            return pair;
        }
        int j = 2; // the first corner past the edge from 0 to 1
        plane.mark(j, "active");
        for (int i = 0; i < n; i++) {
            int k = (i + 1) % n;
            // One caliper lies along the edge i -> k. Turn the other round to the corner farthest
            // from that edge: the next corner is farther exactly when its triangle is larger.
            caliper("caliper", i, i, k);
            caliper("opposite caliper", j, i, k);
            while (cross(i, k, (j + 1) % n) > cross(i, k, j)) {
                plane.mark(j, "idle");
                j = (j + 1) % n;
                plane.mark(j, "active");
                caliper("opposite caliper", j, i, k);
            }
            // j is antipodal to both ends of the edge: the two calipers touch them.
            measure(i, j);
            measure(k, j);
        }
        plane.mark(j, "idle");
        plane.path("caliper", List.of(), false, null);
        plane.path("opposite caliper", List.of(), false, null);
        return pair;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<double[]> outline = new ArrayList<>();
        for (Json corner : input.get("polygon").asList()) {
            plane.add(corner.get(0).asDouble(), corner.get(1).asDouble(), name(outline.size()), "dot");
            outline.add(new double[] {corner.get(0).asDouble(), corner.get(1).asDouble()});
        }
        plane.path("polygon", outline, true, null);
        int[] ends = new RotatingCalipers(plane, t).diameter(outline.size());
        if (ends[0] >= 0) {
            plane.markAll(List.of(ends[0], ends[1]), "path");
        }
    }
}
