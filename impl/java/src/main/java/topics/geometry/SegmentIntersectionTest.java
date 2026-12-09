// Do two line segments intersect? Four orientation tests, and a special case for points on one line.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.List;

public final class SegmentIntersectionTest {
    private SegmentIntersectionTest() {}

    /**
     * Which way the walk a -> b -> c turns: 1 left (counter-clockwise), -1 right, 0 not at all.
     * It is the sign of a cross product: twice the signed area of the triangle a, b, c.
     */
    private static int orientation(TracedPlane plane, Tracer t, String triple, int a, int b, int c) {
        plane.pair(b, c);
        double abx = plane.x(b) - plane.x(a);
        double aby = plane.y(b) - plane.y(a);
        double acx = plane.x(c) - plane.x(a);
        double acy = plane.y(c) - plane.y(a);
        double turn = abx * acy - aby * acx;
        int sign = turn > 0 ? 1 : turn < 0 ? -1 : 0;
        t.set(triple, sign > 0 ? "left turn" : sign < 0 ? "right turn" : "collinear");
        return sign;
    }

    /** Given that c is on the line through a and b: is it on the segment, between a and b? */
    public static boolean onSegment(TracedPlane plane, int a, int b, int c) {
        double x = plane.x(c);
        double y = plane.y(c);
        boolean withinX = Math.min(plane.x(a), plane.x(b)) <= x && x <= Math.max(plane.x(a), plane.x(b));
        boolean withinY = Math.min(plane.y(a), plane.y(b)) <= y && y <= Math.max(plane.y(a), plane.y(b));
        return withinX && withinY;
    }

    /** Do the segments pq and rs have at least one point in common? */
    public static boolean segmentsIntersect(TracedPlane plane, Tracer t, int p, int q, int r, int s) {
        int pqr = orientation(plane, t, "PQR", p, q, r);
        int pqs = orientation(plane, t, "PQS", p, q, s);
        int rsp = orientation(plane, t, "RSP", r, s, p);
        int rsq = orientation(plane, t, "RSQ", r, s, q);

        // The general case: each segment has its two ends strictly on opposite sides of the other's line.
        if (pqr * pqs < 0 && rsp * rsq < 0) {
            t.note("R and S are on opposite sides of PQ, and P and Q on opposite sides of RS: the segments cross");
            return true;
        }
        // The special cases: an end on the other segment's line counts only if it is on the segment itself.
        if (pqr == 0 && onSegment(plane, p, q, r)) {
            t.note("R is on the line PQ and between P and Q: the segments intersect");
            return true;
        }
        if (pqs == 0 && onSegment(plane, p, q, s)) {
            t.note("S is on the line PQ and between P and Q: the segments intersect");
            return true;
        }
        if (rsp == 0 && onSegment(plane, r, s, p)) {
            t.note("P is on the line RS and between R and S: the segments intersect");
            return true;
        }
        if (rsq == 0 && onSegment(plane, r, s, q)) {
            t.note("Q is on the line RS and between R and S: the segments intersect");
            return true;
        }
        t.note("Neither segment crosses the other or has an end on it: the segments do not intersect");
        return false;
    }

    /** The two ends of the segment from a to b, for drawing it. */
    private static List<double[]> segment(TracedPlane plane, int a, int b) {
        return List.of(new double[] {plane.x(a), plane.y(a)}, new double[] {plane.x(b), plane.y(b)});
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        int number = 0;
        for (Json pair : input.get("pairs").asList()) {
            number++;
            t.set("case", pair.get("case").asString());
            Json ends = pair.get("points");
            int p = plane.add(ends.get(0).get(0).asDouble(), ends.get(0).get(1).asDouble(), "P", "dot");
            int q = plane.add(ends.get(1).get(0).asDouble(), ends.get(1).get(1).asDouble(), "Q", "dot");
            int r = plane.add(ends.get(2).get(0).asDouble(), ends.get(2).get(1).asDouble(), "R", "dot");
            int s = plane.add(ends.get(3).get(0).asDouble(), ends.get(3).get(1).asDouble(), "S", "dot");
            List<double[]> first = segment(plane, p, q);
            List<double[]> second = segment(plane, r, s);
            plane.path("segment PQ of pair " + number, first, false, null);
            plane.path("segment RS of pair " + number, second, false, null);
            String verdict = segmentsIntersect(plane, t, p, q, r, s) ? "done" : "rejected";
            plane.path("segment PQ of pair " + number, first, false, verdict);
            plane.path("segment RS of pair " + number, second, false, verdict);
        }
    }
}
