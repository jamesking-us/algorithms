// Ear clipping: triangulate a simple polygon by cutting off one ear at a time.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class EarClipping {
    private EarClipping() {}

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

    /** The shoelace formula: positive when the corners run counter-clockwise. */
    private static double twiceArea(TracedPlane plane, List<Integer> corners) {
        double total = 0.0;
        for (int i = 0; i < corners.size(); i++) {
            int a = corners.get(i);
            int b = corners.get((i + 1) % corners.size());
            total += plane.x(a) * plane.y(b) - plane.x(b) * plane.y(a);
        }
        return total;
    }

    /** Is p inside the counter-clockwise triangle a, b, c, or on its boundary? */
    private static boolean inTriangle(TracedPlane plane, int a, int b, int c, int p) {
        return cross(plane, a, b, p) >= 0 && cross(plane, b, c, p) >= 0 && cross(plane, c, a, p) >= 0;
    }

    /** Where the points are, for drawing a line through them. */
    private static List<double[]> corners(TracedPlane plane, List<Integer> points) {
        List<double[]> positions = new ArrayList<>();
        for (int p : points) {
            positions.add(new double[] {plane.x(p), plane.y(p)});
        }
        return positions;
    }

    /** Can the corner polygon[k] be cut off, along the diagonal between its two neighbours? */
    private static boolean isEar(TracedPlane plane, Tracer t, List<Integer> polygon, int k) {
        int m = polygon.size();
        int a = polygon.get((k + m - 1) % m);
        int b = polygon.get(k);
        int c = polygon.get((k + 1) % m);
        plane.path("candidate", corners(plane, List.of(a, b, c)), true, "active");
        // The polygon must turn left at b, or the triangle lies outside it.
        if (cross(plane, a, b, c) <= 0) {
            t.set("test", name(b) + " is a reflex corner");
            return false;
        }
        // No other corner may lie in the triangle. Only a reflex corner can, so only those are tested.
        for (int i = 0; i < m; i++) {
            int v = polygon.get(i);
            if (v == a || v == b || v == c) {
                continue;
            }
            if (cross(plane, polygon.get((i + m - 1) % m), v, polygon.get((i + 1) % m)) > 0) {
                continue; // convex
            }
            plane.pair(b, v);
            if (inTriangle(plane, a, b, c, v)) {
                t.set("test", name(v) + " is inside");
                return false;
            }
        }
        t.set("test", name(b) + " is an ear");
        return true;
    }

    /** Return n - 2 triangles that cover the simple polygon with corners 0 .. n-1, in order. */
    public static List<int[]> earClipping(TracedPlane plane, Tracer t, int n) {
        List<Integer> polygon = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            polygon.add(i);
        }
        if (twiceArea(plane, polygon) < 0) {
            Collections.reverse(polygon);
            t.note("The corners run clockwise: walk them the other way, so that the inside is on the left");
        }
        List<int[]> triangles = new ArrayList<>();
        int k = 0;
        int misses = 0; // corners tested since the last ear; a simple polygon always has an ear
        while (polygon.size() > 3 && misses < polygon.size()) {
            int m = polygon.size();
            plane.mark(polygon.get(k), "active");
            if (isEar(plane, t, polygon, k)) {
                int a = polygon.get((k + m - 1) % m);
                int b = polygon.get(k);
                int c = polygon.get((k + 1) % m);
                triangles.add(new int[] {a, b, c});
                plane.path("triangle " + name(a) + name(b) + name(c), corners(plane, List.of(a, b, c)), true, "done");
                plane.mark(b, "done");
                polygon.remove(k);
                plane.path("polygon", corners(plane, polygon), true, null);
                t.set("triangles", triangles.size());
                k = k % polygon.size(); // go on with the corner after the ear
                misses = 0;
            } else {
                plane.mark(polygon.get(k), "idle");
                k = (k + 1) % m;
                misses++;
            }
        }
        plane.path("candidate", List.of(), false, null);
        if (polygon.size() == 3) {
            int a = polygon.get(0);
            int b = polygon.get(1);
            int c = polygon.get(2);
            triangles.add(new int[] {a, b, c});
            plane.path("triangle " + name(a) + name(b) + name(c), corners(plane, polygon), true, "done");
            t.set("triangles", triangles.size());
        }
        return triangles;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Clipped");
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Integer> all = new ArrayList<>();
        for (Json corner : input.get("polygon").asList()) {
            all.add(plane.add(corner.get(0).asDouble(), corner.get(1).asDouble(), name(all.size()), "dot"));
        }
        int n = all.size();
        plane.path("polygon", corners(plane, all), true, null);
        earClipping(plane, t, n);
        plane.path("polygon", corners(plane, all), true, null);
    }
}
