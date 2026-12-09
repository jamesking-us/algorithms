// Cohen-Sutherland line clipping: cut a segment down to the part inside a rectangle.
//
// Each end gets a four-bit outcode saying which of the rectangle's four lines it lies beyond.
// Two zero codes mean the whole segment is inside; a bit the two codes share means both ends are
// beyond the same line, so the whole segment is outside. Otherwise move one outside end to where
// the segment crosses one of the lines it is beyond, and look at the codes again.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.List;

public final class CohenSutherlandClipping {
    private CohenSutherlandClipping() {}

    private static final int TOP = 8;
    private static final int BOTTOM = 4;
    private static final int RIGHT = 2;
    private static final int LEFT = 1;
    private static final int[] BITS = {TOP, BOTTOM, RIGHT, LEFT};
    private static final List<String> EDGES = List.of("top", "bottom", "right", "left");

    /** The clipping rectangle. */
    public record Window(double xMin, double yMin, double xMax, double yMax) {}

    /** Which of the window's four lines the point (x, y) is beyond. A point on a line is not beyond it. */
    public static int outcode(Window w, double x, double y) {
        int code = 0;
        if (y > w.yMax()) {
            code |= TOP;
        } else if (y < w.yMin()) {
            code |= BOTTOM;
        }
        if (x > w.xMax()) {
            code |= RIGHT;
        } else if (x < w.xMin()) {
            code |= LEFT;
        }
        return code;
    }

    /** Write an outcode into its row of the table, one bit per column. */
    private static void showCode(TracedGrid codes, int row, int code) {
        for (int c = 0; c < 4; c++) {
            codes.set(row, c, (code & BITS[c]) != 0 ? 1 : 0);
        }
    }

    private static List<double[]> segment(double x0, double y0, double x1, double y1) {
        return List.of(new double[] {x0, y0}, new double[] {x1, y1});
    }

    /** Clip segment k, between points p and q. Returns the part inside the window, or null if there is none. */
    public static double[] clip(TracedPlane plane, TracedGrid codes, Tracer t, Window w, int p, int q, int k) {
        double x0 = plane.x(p);
        double y0 = plane.y(p);
        double x1 = plane.x(q);
        double y1 = plane.y(q);
        double startX0 = x0;
        double startY0 = y0;
        double startX1 = x1;
        double startY1 = y1;
        int code0 = outcode(w, x0, y0);
        showCode(codes, 0, code0);
        int code1 = outcode(w, x1, y1);
        showCode(codes, 1, code1);
        while (true) {
            if ((code0 | code1) == 0) {
                t.note("Both outcodes are 0000: the whole segment is inside. Keep it.");
                plane.path("segment " + k, segment(x0, y0, x1, y1), false, "done");
                plane.markAll(List.of(p, q), "done");
                return new double[] {x0, y0, x1, y1};
            }
            if ((code0 & code1) != 0) {
                t.note("The outcodes share a bit: both ends are beyond the same line. Nothing is inside.");
                plane.path("segment " + k, segment(x0, y0, x1, y1), false, "rejected");
                plane.markAll(List.of(p, q), "rejected");
                return null;
            }
            // At least one end is outside, and the segment may still cross the window: move that end
            // to where the segment crosses the first line its code says it is beyond.
            int row = code0 != 0 ? 0 : 1;
            int code = code0 != 0 ? code0 : code1;
            int column;
            double x;
            double y;
            List<double[]> line;
            if ((code & TOP) != 0) {
                column = 0;
                x = x0 + (x1 - x0) * (w.yMax() - y0) / (y1 - y0);
                y = w.yMax();
                line = segment(plane.xMin(), w.yMax(), plane.xMax(), w.yMax());
            } else if ((code & BOTTOM) != 0) {
                column = 1;
                x = x0 + (x1 - x0) * (w.yMin() - y0) / (y1 - y0);
                y = w.yMin();
                line = segment(plane.xMin(), w.yMin(), plane.xMax(), w.yMin());
            } else if ((code & RIGHT) != 0) {
                column = 2;
                x = w.xMax();
                y = y0 + (y1 - y0) * (w.xMax() - x0) / (x1 - x0);
                line = segment(w.xMax(), plane.yMin(), w.xMax(), plane.yMax());
            } else {
                column = 3;
                x = w.xMin();
                y = y0 + (y1 - y0) * (w.xMin() - x0) / (x1 - x0);
                line = segment(w.xMin(), plane.yMin(), w.xMin(), plane.yMax());
            }
            t.set("clip against", EDGES.get(column));
            codes.mark(row, column, "pivot");
            plane.path("clip line", line, false, "pivot");
            // Everything from the original end to the crossing is outside: grey it out, then move the end.
            if (row == 0) {
                plane.path("piece cut off at P" + k, segment(startX0, startY0, x, y), false, "rejected");
                plane.move(p, x, y);
                x0 = x;
                y0 = y;
                code0 = outcode(w, x0, y0);
            } else {
                plane.path("piece cut off at Q" + k, segment(startX1, startY1, x, y), false, "rejected");
                plane.move(q, x, y);
                x1 = x;
                y1 = y;
                code1 = outcode(w, x1, y1);
            }
            plane.path("segment " + k, segment(x0, y0, x1, y1), false, "active");
            plane.path("clip line", List.of(), false, null);
            codes.mark(row, column, "idle");
            showCode(codes, row, row == 0 ? code0 : code1);
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Window");
        t.legend("pivot", "Clip line");
        t.legend("active", "Being clipped");
        t.legend("done", "Kept");
        t.legend("rejected", "Cut off");
        TracedPlane plane = t.plane("plane", input.get("plane"));
        Json bounds = input.get("window");
        Window w = new Window(bounds.get(0).asDouble(), bounds.get(1).asDouble(), bounds.get(2).asDouble(),
                bounds.get(3).asDouble());
        plane.path("window", List.of(new double[] {w.xMin(), w.yMin()}, new double[] {w.xMax(), w.yMin()},
                new double[] {w.xMax(), w.yMax()}, new double[] {w.xMin(), w.yMax()}), true, "target");
        TracedGrid codes = t.table("outcodes", List.of("P", "Q"), EDGES);
        int k = 0;
        for (Json ends : input.get("segments").asList()) {
            k++;
            int p = plane.add(ends.get(0).asDouble(), ends.get(1).asDouble(), "P" + k, "dot");
            int q = plane.add(ends.get(2).asDouble(), ends.get(3).asDouble(), "Q" + k, "dot");
            plane.path("segment " + k, segment(plane.x(p), plane.y(p), plane.x(q), plane.y(q)), false, "active");
            clip(plane, codes, t, w, p, q, k);
        }
    }
}
