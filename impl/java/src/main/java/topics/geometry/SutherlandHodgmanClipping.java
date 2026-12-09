// Sutherland-Hodgman polygon clipping: cut a polygon down to the part inside a convex window.
//
// Clip against one edge of the window at a time. Each pass walks round the polygon and keeps the
// part on the inner side of that one line: a vertex inside is kept, and where an edge crosses the
// line a new vertex is made at the crossing. The output of one pass is the input of the next.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SutherlandHodgmanClipping {
    private SutherlandHodgmanClipping() {}

    private static final double FAR = 100.0; // how far to extend a window edge each way, to draw the whole line it lies on

    /** Positive when p is left of the directed line a -> b, negative when right, zero when on it. */
    public static double cross(double ax, double ay, double bx, double by, double px, double py) {
        return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
    }

    /** The polygon's vertices by name, for the variables panel. */
    private static String names(List<String> labels, List<Integer> polygon) {
        if (polygon.isEmpty()) {
            return "(empty)";
        }
        List<String> parts = new ArrayList<>();
        for (int p : polygon) {
            parts.add(labels.get(p));
        }
        return String.join(" ", parts);
    }

    private static List<double[]> positions(TracedPlane plane, List<Integer> polygon) {
        List<double[]> out = new ArrayList<>();
        for (int p : polygon) {
            out.add(new double[] {plane.x(p), plane.y(p)});
        }
        return out;
    }

    /** Add point p to the end of this pass's output, and to the line drawn through it. */
    private static void keep(TracedPlane plane, Tracer t, List<String> labels, List<Integer> output, int p) {
        output.add(p);
        if (output.size() == 1) {
            plane.path("output", List.<double[]>of(new double[] {plane.x(p), plane.y(p)}), false, "tree");
        } else {
            plane.extend("output", plane.x(p), plane.y(p));
        }
        t.set("output", names(labels, output));
    }

    /**
     * Keep the part of the polygon left of the line a -> b. Returns the new polygon's vertices.
     * {@code labels} names every point so far; the first {@code corners} are the polygon's own
     * corners and the rest are crossings, numbered from 1.
     */
    private static List<Integer> clipPass(TracedPlane plane, Tracer t, List<String> labels, int corners,
            List<Integer> polygon, double ax, double ay, double bx, double by) {
        List<Integer> output = new ArrayList<>();
        int s = polygon.getLast();
        for (int e : polygon) {
            plane.pair(s, e);
            double sSide = cross(ax, ay, bx, by, plane.x(s), plane.y(s));
            double eSide = cross(ax, ay, bx, by, plane.x(e), plane.y(e));
            if ((sSide >= 0) != (eSide >= 0)) {
                // The edge s -> e crosses the line: make a vertex where it does.
                double x = plane.x(s) + (plane.x(e) - plane.x(s)) * sSide / (sSide - eSide);
                double y = plane.y(s) + (plane.y(e) - plane.y(s)) * sSide / (sSide - eSide);
                labels.add(String.valueOf(labels.size() - corners + 1));
                int crossing = plane.add(x, y, labels.getLast(), "diamond");
                keep(plane, t, labels, output, crossing);
            }
            if (eSide >= 0) { // e is inside, or on the line: keep it
                plane.mark(e, "done");
                keep(plane, t, labels, output, e);
            } else {
                plane.mark(e, "rejected");
            }
            s = e;
        }
        return output;
    }

    /** Clip the polygon against each edge of the convex window, given counter-clockwise. Returns what is left. */
    public static List<Integer> sutherlandHodgman(TracedPlane plane, Tracer t, List<String> labels, List<Integer> polygon,
            List<double[]> window) {
        int corners = labels.size();
        for (int i = 0; i < window.size(); i++) {
            double ax = window.get(i)[0];
            double ay = window.get(i)[1];
            double bx = window.get((i + 1) % window.size())[0];
            double by = window.get((i + 1) % window.size())[1];
            double[] farA = {ax - FAR * (bx - ax), ay - FAR * (by - ay)};
            double[] farB = {bx + FAR * (bx - ax), by + FAR * (by - ay)};
            plane.path("clip line", List.of(farA, farB), false, "pivot");
            t.set("input", names(labels, polygon));
            t.set("output", names(labels, List.of()));
            polygon = clipPass(plane, t, labels, corners, polygon, ax, ay, bx, by);
            plane.path("output", List.of(), false, null);
            if (polygon.isEmpty()) {
                plane.path("polygon", List.of(), false, null);
                t.note("Nothing is left: the polygon and the window do not overlap.");
                break;
            }
            plane.path("polygon", positions(plane, polygon), true, "active");
        }
        plane.path("clip line", List.of(), false, null);
        if (!polygon.isEmpty()) {
            plane.path("polygon", positions(plane, polygon), true, "done");
        }
        return polygon;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Window");
        t.legend("pivot", "Clip line");
        t.legend("active", "Polygon");
        t.legend("tree", "Output of this pass");
        t.legend("done", "Inside");
        t.legend("rejected", "Outside");
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<double[]> window = new ArrayList<>();
        for (Json corner : input.get("window").asList()) {
            window.add(new double[] {corner.get(0).asDouble(), corner.get(1).asDouble()});
        }
        plane.path("window", window, true, "target");
        List<String> labels = new ArrayList<>();
        List<Integer> polygon = new ArrayList<>();
        for (Json corner : input.get("polygon").asList()) {
            labels.add(String.valueOf((char) ('A' + labels.size())));
            polygon.add(plane.add(corner.get(0).asDouble(), corner.get(1).asDouble(), labels.getLast(), "dot"));
        }
        plane.path("polygon", positions(plane, polygon), true, "active");
        sutherlandHodgman(plane, t, labels, polygon, window);
    }
}
