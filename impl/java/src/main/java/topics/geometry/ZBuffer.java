// Z-buffer rasterization: draw overlapping triangles in any order and let each pixel keep the nearest.
//
// Besides the colour of every pixel, keep its depth: how far away the surface drawn there is.
// To draw a triangle, find the pixels whose centres it covers and, for each one, work out the
// triangle's depth there. Paint the pixel only if that depth is nearer than the one stored.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ZBuffer {
    private ZBuffer() {}

    /** The colour of each triangle in turn. */
    private static final String[] STATES = {"frontier", "active", "tree", "pivot", "target"};

    /** Twice the signed area of the triangle a, b, p: positive when p is to the left of the line a -> b. */
    private static double edge(double ax, double ay, double bx, double by, double px, double py) {
        return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
    }

    /** Rasterize one triangle into the buffers. Returns how many pixels it painted and how many were hidden. */
    public static int[] drawTriangle(TracedGrid depth, TracedGrid colour, Tracer t, String name, String state,
            double[][] corners) {
        double x0 = corners[0][0];
        double y0 = corners[0][1];
        double z0 = corners[0][2];
        double x1 = corners[1][0];
        double y1 = corners[1][1];
        double z1 = corners[1][2];
        double x2 = corners[2][0];
        double y2 = corners[2][1];
        double z2 = corners[2][2];
        double area = edge(x0, y0, x1, y1, x2, y2);
        if (area < 0) { // listed clockwise: swap two corners so that "inside" means left of every edge
            double swap = x1;
            x1 = x2;
            x2 = swap;
            swap = y1;
            y1 = y2;
            y2 = swap;
            swap = z1;
            z1 = z2;
            z2 = swap;
            area = -area;
        }
        if (area == 0) {
            return new int[] {0, 0}; // seen edge-on: it covers no area
        }
        int rows = depth.rows();
        int cols = depth.cols();
        int left = Math.max((int) Math.min(x0, Math.min(x1, x2)), 0);
        int right = Math.min((int) Math.max(x0, Math.max(x1, x2)), cols - 1);
        int bottom = Math.max((int) Math.min(y0, Math.min(y1, y2)), 0);
        int top = Math.min((int) Math.max(y0, Math.max(y1, y2)), rows - 1);

        int painted = 0;
        int hidden = 0;
        for (int py = top; py >= bottom; py--) {
            for (int px = left; px <= right; px++) {
                double cx = px + 0.5; // the pixel's centre
                double cy = py + 0.5;
                double w0 = edge(x1, y1, x2, y2, cx, cy);
                double w1 = edge(x2, y2, x0, y0, cx, cy);
                double w2 = edge(x0, y0, x1, y1, cx, cy);
                if (w0 < 0 || w1 < 0 || w2 < 0) {
                    continue; // the centre is outside the triangle
                }
                // The weights say how near the centre is to each corner; they blend the corners' depths.
                double z = (w0 * z0 + w1 * z1 + w2 * z2) / area;
                int r = rows - 1 - py;
                double stored = depth.getReal(r, px);
                if (z < stored) {
                    depth.setReal(r, px, z);
                    colour.setText(r, px, name);
                    colour.mark(r, px, state);
                    painted++;
                } else {
                    hidden++;
                }
            }
        }
        t.set("painted", painted);
        t.set("hidden", hidden);
        return new int[] {painted, hidden};
    }

    private static String quoted(List<String> labels) {
        StringBuilder out = new StringBuilder("[");
        for (int i = 0; i < labels.size(); i++) {
            out.append(i > 0 ? "," : "").append('"').append(labels.get(i)).append('"');
        }
        return out.append(']').toString();
    }

    public static void run(Json input, Tracer t) {
        int width = input.get("width").asInt();
        int height = input.get("height").asInt();
        double far = input.get("far").asDouble();
        List<String> rows = new ArrayList<>();
        for (int y = height - 1; y >= 0; y--) {
            rows.add(String.valueOf(y));
        }
        List<String> cols = new ArrayList<>();
        for (int x = 0; x < width; x++) {
            cols.add(String.valueOf(x));
        }
        TracedPlane scene = t.plane("scene",
                Json.parse("{\"x_min\":0,\"x_max\":" + width + ",\"y_min\":0,\"y_max\":" + height + "}"));
        List<double[][]> triangles = new ArrayList<>();
        for (Json shape : input.get("triangles").asList()) {
            double[][] corners = new double[3][];
            for (int k = 0; k < 3; k++) {
                Json c = shape.get(k);
                corners[k] = new double[] {c.get(0).asDouble(), c.get(1).asDouble(), c.get(2).asDouble()};
            }
            triangles.add(corners);
        }
        for (int k = 0; k < triangles.size(); k++) {
            String name = String.valueOf((char) ('A' + k));
            String state = STATES[k % STATES.length];
            double[][] corners = triangles.get(k);
            t.legend(state, "Triangle " + name);
            List<double[]> outline = new ArrayList<>();
            for (double[] c : corners) {
                outline.add(new double[] {c[0], c[1]});
            }
            scene.path(name, outline, true, state);
            int centre = scene.add((corners[0][0] + corners[1][0] + corners[2][0]) / 3.0,
                    (corners[0][1] + corners[1][1] + corners[2][1]) / 3.0, name, "diamond");
            scene.mark(centre, state);
        }
        // Every pixel starts as far away as anything can be, with no colour.
        StringBuilder values = new StringBuilder("[");
        for (int r = 0; r < height; r++) {
            values.append(r > 0 ? "," : "").append('[');
            for (int c = 0; c < width; c++) {
                values.append(c > 0 ? "," : "").append(far);
            }
            values.append(']');
        }
        values.append(']');
        TracedGrid depth = t.grid("depth", Json.parse("{\"values\":" + values + ",\"row_labels\":" + quoted(rows)
                + ",\"col_labels\":" + quoted(cols) + "}"));
        TracedGrid colour = t.table("colour", rows, cols);
        for (int k = 0; k < triangles.size(); k++) {
            String name = String.valueOf((char) ('A' + k));
            t.note("Draw triangle " + name);
            drawTriangle(depth, colour, t, name, STATES[k % STATES.length], triangles.get(k));
        }
    }
}
