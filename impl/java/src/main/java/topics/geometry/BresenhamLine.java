// Bresenham's line: the pixels nearest a straight line, found with integer additions only.
//
// Step one pixel at a time along the axis the line covers more of. An integer error term tracks
// how far the true line has drifted from the pixel being drawn; once the drift passes half a
// pixel, take one step along the other axis too. Everything is doubled so the half is an integer.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BresenhamLine {
    private BresenhamLine() {}

    /** Light pixel (x, y) and write the error term into it. y grows upward, so row 0 is the top. */
    private static void light(TracedGrid pixels, boolean[][] lit, int x, int y, int error) {
        int r = pixels.rows() - 1 - y;
        pixels.set(r, x, error);
        pixels.mark(r, x, lit[y][x] ? "path" : "done");
        lit[y][x] = true;
    }

    /** Light the pixels of the line from (x0, y0) to (x1, y1), in any of the eight octants. Returns them in order. */
    public static List<int[]> bresenham(TracedGrid pixels, Tracer t, boolean[][] lit, int x0, int y0, int x1, int y1) {
        int dx = Math.abs(x1 - x0);
        int dy = Math.abs(y1 - y0);
        int sx = x1 >= x0 ? 1 : -1;
        int sy = y1 >= y0 ? 1 : -1;
        // The octant comes down to three choices: which axis is longer, and which way each one runs.
        boolean steep = dy > dx;
        int major = steep ? dy : dx;
        int minor = steep ? dx : dy;
        t.set("major axis", steep ? "y" : "x");
        t.set("step", "(" + sx + ", " + sy + ")");
        int error = 2 * minor - major; // twice the drift past the half-pixel mark, measured in units of 1 / major
        int x = x0;
        int y = y0;
        List<int[]> line = new ArrayList<>();
        for (int i = 0; i <= major; i++) {
            t.set("error", error);
            light(pixels, lit, x, y, error);
            line.add(new int[] {x, y});
            if (error > 0) { // the line has drifted more than half a pixel: step along the minor axis as well
                if (steep) {
                    x += sx;
                } else {
                    y += sy;
                }
                error -= 2 * major;
            }
            error += 2 * minor;
            if (steep) {
                y += sy;
            } else {
                x += sx;
            }
        }
        return line;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Lit");
        t.legend("path", "Lit again");
        t.legend("target", "End point");
        int width = input.get("width").asInt();
        int height = input.get("height").asInt();
        List<String> rows = new ArrayList<>();
        for (int y = height - 1; y >= 0; y--) {
            rows.add(String.valueOf(y));
        }
        List<String> cols = new ArrayList<>();
        for (int x = 0; x < width; x++) {
            cols.add(String.valueOf(x));
        }
        TracedGrid pixels = t.table("pixels", rows, cols);
        boolean[][] lit = new boolean[height][width];
        for (Json line : input.get("lines").asList()) {
            int[] ends = line.asIntArray();
            t.note("Draw a line from (" + ends[0] + ", " + ends[1] + ") to (" + ends[2] + ", " + ends[3] + ")");
            pixels.mark(height - 1 - ends[3], ends[2], "target");
            bresenham(pixels, t, lit, ends[0], ends[1], ends[2], ends[3]);
        }
    }
}
