// Xiaolin Wu's line: an anti-aliased line that lights two pixels in every column, in proportion.
//
// Step one pixel at a time along the axis the line covers more of, as Bresenham does. In each
// column the true line passes between two pixels; light both, each with the share of the line
// that is nearer to it. The fractional part of the line's height decides the split.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class WuLine {
    private WuLine() {}

    /**
     * Add `coverage` of ink to pixel (x, y). y grows upward, so row 0 is the top. Ink already there
     * (from another line) is kept: the new ink covers the share of the pixel that is still blank, so a
     * pixel never gets brighter than 1.
     */
    private static void plot(TracedGrid wu, int x, int y, double coverage) {
        int r = wu.rows() - 1 - y;
        if (coverage <= 0.0 || r < 0 || r >= wu.rows() || x < 0 || x >= wu.cols()) {
            return;
        }
        double old = wu.getReal(r, x);
        double brightness = old + coverage - old * coverage;
        wu.setReal(r, x, brightness);
        wu.mark(r, x, brightness >= 0.5 ? "done" : "visited");
    }

    /** Draw the line from (x0, y0) to (x1, y1) into `wu`, and the one-pixel-per-column line into `jagged`. */
    public static void wuLine(TracedGrid wu, TracedGrid jagged, Tracer t, int x0, int y0, int x1, int y1) {
        // Walk along the longer axis, left to right. A steep line is drawn with x and y swapped.
        boolean steep = Math.abs(y1 - y0) > Math.abs(x1 - x0);
        if (steep) {
            int swap = x0;
            x0 = y0;
            y0 = swap;
            swap = x1;
            x1 = y1;
            y1 = swap;
        }
        if (x0 > x1) {
            int swap = x0;
            x0 = x1;
            x1 = swap;
            swap = y0;
            y0 = y1;
            y1 = swap;
        }
        int dx = x1 - x0;
        int dy = y1 - y0;
        t.set("gradient", dx != 0 ? (double) dy / dx : 0.0);

        for (int x = x0; x <= x1; x++) {
            // Where the true line crosses this column. The product is a whole number, so the end lands exactly.
            double y = dx != 0 ? y0 + (double) (dy * (x - x0)) / dx : (double) y0;
            int below = (int) Math.floor(y);
            double fraction = y - below;
            t.set("y", y);
            // The pixel below gets the share the line is far from the one above, and vice versa.
            plot(wu, steep ? below : x, steep ? x : below, 1.0 - fraction);
            plot(wu, steep ? below + 1 : x, steep ? x : below + 1, fraction);
            // Bresenham lights only the nearer of the two pixels, at full brightness.
            int nearest = fraction > 0.5 ? below + 1 : below;
            int a = steep ? nearest : x;
            int b = steep ? x : nearest;
            int r = jagged.rows() - 1 - b;
            jagged.set(r, a, 1);
            jagged.mark(r, a, "done");
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Half covered or more");
        t.legend("visited", "Less than half covered");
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
        TracedGrid wu = t.table("anti-aliased", rows, cols);
        TracedGrid jagged = t.table("one pixel per column", rows, cols);
        for (Json line : input.get("lines").asList()) {
            int[] ends = line.asIntArray();
            t.note("Draw a line from (" + ends[0] + ", " + ends[1] + ") to (" + ends[2] + ", " + ends[3] + ")");
            wuLine(wu, jagged, t, ends[0], ends[1], ends[2], ends[3]);
        }
    }
}
