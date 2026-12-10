// Half-plane intersection: the region on the left of every one of n directed lines, in O(n log n).
//
// Sort the lines by direction. Then go through them in that order, keeping a deque of the lines
// that still bound the region. A new line can make the corner at either end of the deque
// infeasible: pop that end, and repeat. Finally trim the ends against each other. The corners
// between neighbouring lines in the deque are the corners of the region.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class HalfPlaneIntersection {
    private HalfPlaneIntersection() {}

    /** How far outside a half-plane a point must be to count as outside it. */
    private static final double EPS = 1e-9;

    /** The points to the left of the directed line through (px, py) with direction (dx, dy). */
    public record HalfPlane(String name, double px, double py, double dx, double dy) {
        /** Is (x, y) strictly to the right of the line? */
        boolean outside(double x, double y) {
            return dx * (y - py) - dy * (x - px) < -EPS;
        }

        boolean outside(double[] p) {
            return outside(p[0], p[1]);
        }
    }

    /** Does the direction point into the upper half (angles from 0 up to, not including, 180 degrees)? */
    private static boolean upper(HalfPlane h) {
        return h.dy() > 0 || (h.dy() == 0 && h.dx() > 0);
    }

    /** Order by the angle of the direction, counter-clockwise from the positive x axis, without computing it. */
    private static int byDirection(HalfPlane a, HalfPlane b) {
        if (upper(a) != upper(b)) {
            return upper(a) ? -1 : 1;
        }
        double turn = a.dx() * b.dy() - a.dy() * b.dx();
        if (turn != 0) {
            return turn > 0 ? -1 : 1;
        }
        return 0;
    }

    /** Where the two lines cross. They must not be parallel. */
    private static double[] meet(HalfPlane a, HalfPlane b) {
        double t = ((b.px() - a.px()) * b.dy() - (b.py() - a.py()) * b.dx()) / (a.dx() * b.dy() - a.dy() * b.dx());
        return new double[] {a.px() + t * a.dx(), a.py() + t * a.dy()};
    }

    private static boolean parallel(HalfPlane a, HalfPlane b) {
        return a.dx() * b.dy() - a.dy() * b.dx() == 0;
    }

    /** Two points far along the line either way, so that the drawing, clipped to the plane, crosses it. */
    private static List<double[]> lineEnds(TracedPlane plane, HalfPlane h) {
        double span = plane.xMax() - plane.xMin() + plane.yMax() - plane.yMin();
        double reach = span / Math.max(Math.abs(h.dx()), Math.abs(h.dy()));
        return List.of(new double[] {h.px() - reach * h.dx(), h.py() - reach * h.dy()},
                new double[] {h.px() + reach * h.dx(), h.py() + reach * h.dy()});
    }

    /** Draw the corners between neighbouring lines in the deque: the boundary of the region so far. */
    private static void showChain(TracedPlane plane, List<HalfPlane> deque, boolean closed) {
        List<double[]> corners = new ArrayList<>();
        for (int k = 0; k + 1 < deque.size(); k++) {
            corners.add(meet(deque.get(k), deque.get(k + 1)));
        }
        if (closed) {
            corners.add(meet(deque.get(deque.size() - 1), deque.get(0)));
        }
        plane.path("region", corners, closed, closed ? "done" : "active");
    }

    /** The area of a polygon whose corners run counter-clockwise (the shoelace formula). */
    private static double area(List<double[]> corners) {
        double twice = 0.0;
        for (int k = 0; k < corners.size(); k++) {
            double[] a = corners.get(k);
            double[] b = corners.get((k + 1) % corners.size());
            twice += a[0] * b[1] - b[0] * a[1];
        }
        return twice / 2.0;
    }

    /** Report the corners and the area of the region. */
    private static List<double[]> finish(TracedPlane plane, Tracer t, List<double[]> corners) {
        if (corners.isEmpty()) {
            plane.path("region", List.of(), false, null);
        }
        t.set("corners", corners.size());
        t.set("area", area(corners));
        return corners;
    }

    /** A line no longer bounds the region: grey it out. */
    private static void drop(TracedPlane plane, HalfPlane h) {
        plane.path(h.name(), lineEnds(plane, h), false, "rejected");
    }

    private static void popBack(TracedPlane plane, TracedText text, List<HalfPlane> deque) {
        HalfPlane last = deque.remove(deque.size() - 1);
        drop(plane, last);
        text.remove(deque.size());
    }

    private static void popFront(TracedPlane plane, TracedText text, List<HalfPlane> deque) {
        HalfPlane first = deque.remove(0);
        drop(plane, first);
        text.remove(0);
    }

    private static HalfPlane last(List<HalfPlane> deque, int fromEnd) {
        return deque.get(deque.size() - fromEnd);
    }

    /** Return the corners of the region inside every half-plane, counter-clockwise; empty if there is none. */
    public static List<double[]> intersect(TracedPlane plane, TracedText text, Tracer t, List<HalfPlane> lines) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < lines.size(); i++) {
            order.add(i);
        }
        order.sort((i, j) -> {
            int c = byDirection(lines.get(i), lines.get(j));
            return c != 0 ? c : Integer.compare(i, j);
        });
        List<HalfPlane> deque = new ArrayList<>();
        for (int i : order) {
            HalfPlane h = lines.get(i);
            plane.path(h.name(), lineEnds(plane, h), false, "pivot");
            // A corner at either end of the deque that lies outside the new half-plane is cut off.
            while (deque.size() >= 2 && h.outside(meet(last(deque, 1), last(deque, 2)))) {
                popBack(plane, text, deque);
                showChain(plane, deque, false);
            }
            while (deque.size() >= 2 && h.outside(meet(deque.get(0), deque.get(1)))) {
                popFront(plane, text, deque);
                showChain(plane, deque, false);
            }
            if (!deque.isEmpty() && parallel(h, last(deque, 1))) {
                HalfPlane back = last(deque, 1);
                if (h.dx() * back.dx() + h.dy() * back.dy() < 0) {
                    t.note(h.name() + " faces " + back.name() + " with nothing between them: the region is empty");
                    return finish(plane, t, new ArrayList<>());
                }
                if (!h.outside(back.px(), back.py())) {
                    drop(plane, h); // the same direction, but further out: it adds nothing
                    continue;
                }
                popBack(plane, text, deque); // the same direction, further in: it replaces the last line
            }
            deque.add(h);
            text.append(h.name());
            plane.path(h.name(), lineEnds(plane, h), false, "active");
            showChain(plane, deque, false);
        }

        // The two ends can still cut each other off.
        while (deque.size() >= 3 && deque.get(0).outside(meet(last(deque, 1), last(deque, 2)))) {
            popBack(plane, text, deque);
            showChain(plane, deque, false);
        }
        while (deque.size() >= 3 && last(deque, 1).outside(meet(deque.get(0), deque.get(1)))) {
            popFront(plane, text, deque);
            showChain(plane, deque, false);
        }
        if (deque.size() < 3 || parallel(last(deque, 1), deque.get(0))) {
            t.note("Too few lines are left to close a region: it is empty");
            return finish(plane, t, new ArrayList<>());
        }
        List<double[]> corners = new ArrayList<>();
        for (int k = 0; k < deque.size(); k++) {
            corners.add(meet(deque.get(k), deque.get((k + 1) % deque.size())));
        }
        if (area(corners) <= EPS) {
            // The sweep assumes the answer has some area; when the lines only touch, what is left is a sliver of nothing.
            t.note("The lines leave at most a point or a segment: no region");
            return finish(plane, t, new ArrayList<>());
        }
        showChain(plane, deque, true);
        return finish(plane, t, corners);
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Line being added");
        t.legend("active", "Line in the deque");
        t.legend("rejected", "Line dropped");
        t.legend("done", "Region");
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<HalfPlane> lines = new ArrayList<>();
        List<Json> given = input.get("lines").asList();
        for (int k = 0; k < given.size(); k++) {
            Json line = given.get(k);
            double x0 = line.get(0).asDouble();
            double y0 = line.get(1).asDouble();
            double x1 = line.get(2).asDouble();
            double y1 = line.get(3).asDouble();
            HalfPlane h = new HalfPlane(String.valueOf((char) ('A' + k)), x0, y0, x1 - x0, y1 - y0);
            lines.add(h);
            plane.path(h.name(), lineEnds(plane, h), false, null);
            plane.add((x0 + x1) / 2.0, (y0 + y1) / 2.0, h.name(), "dot");
        }
        // The four sides of the plane, counter-clockwise, keep the region bounded.
        double xMin = plane.xMin();
        double xMax = plane.xMax();
        double yMin = plane.yMin();
        double yMax = plane.yMax();
        lines.add(new HalfPlane("s", xMin, yMin, 1.0, 0.0));
        lines.add(new HalfPlane("e", xMax, yMin, 0.0, 1.0));
        lines.add(new HalfPlane("n", xMax, yMax, -1.0, 0.0));
        lines.add(new HalfPlane("w", xMin, yMax, 0.0, -1.0));
        TracedText text = t.text("deque", "");
        intersect(plane, text, t, lines);
    }
}
