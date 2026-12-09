// Point in polygon by ray casting: shoot a ray to the right and count the edges it crosses.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PointInPolygon {
    private PointInPolygon() {}

    /** Point names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + i / 26;
    }

    /**
     * Is the point inside the polygon? The polygon lists the corners in order, each as {x, y}; the last
     * joins the first. A point exactly on the boundary may be reported either way.
     */
    public static boolean inside(TracedPlane plane, Tracer t, List<double[]> polygon, int point) {
        double x = plane.x(point);
        double y = plane.y(point);
        plane.path("ray", List.of(new double[] {x, y}, new double[] {plane.xMax(), y}), false, "active");
        int crossings = 0;
        List<Integer> marks = new ArrayList<>();
        t.set("crossings", crossings);
        for (int i = 0; i < polygon.size(); i++) {
            double ax = polygon.get(i)[0];
            double ay = polygon.get(i)[1];
            double bx = polygon.get((i + 1) % polygon.size())[0];
            double by = polygon.get((i + 1) % polygon.size())[1];
            plane.path("edge", List.of(new double[] {ax, ay}, new double[] {bx, by}), false, "frontier");
            // The half-open rule: an end exactly level with the point counts as below it. An edge then
            // meets the ray's line only if exactly one of its ends is above, and a level edge never does.
            if ((ay > y) != (by > y)) {
                // Where the edge is level with the point. It is a crossing if that is to the right.
                double levelX = ax + (y - ay) * (bx - ax) / (by - ay);
                if (levelX > x) {
                    crossings++;
                    marks.add(plane.add(levelX, y, null, "diamond"));
                    t.set("crossings", crossings);
                }
            }
        }
        // Each crossing passes from inside to outside or back, and far to the right is outside.
        boolean odd = crossings % 2 == 1;
        plane.mark(point, odd ? "done" : "rejected");
        if (!marks.isEmpty()) {
            plane.removeAll(marks);
        }
        return odd;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<double[]> polygon = new ArrayList<>();
        for (Json corner : input.get("polygon").asList()) {
            polygon.add(new double[] {corner.get(0).asDouble(), corner.get(1).asDouble()});
        }
        plane.path("polygon", polygon, true, null);
        int count = 0;
        for (Json query : input.get("queries").asList()) {
            int point = plane.add(query.get(0).asDouble(), query.get(1).asDouble(), name(count), "dot");
            inside(plane, t, polygon, point);
            count++;
        }
        plane.path("edge", List.of(), false, null);
        plane.path("ray", List.of(), false, null);
    }
}
