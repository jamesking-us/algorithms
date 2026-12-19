// Space-filling curves on a 2^k by 2^k grid. The Z-order (Morton) curve numbers a cell by interleaving the bits
// of x and y; the Hilbert curve does the same with a rotation of the quadrant at every level, so that consecutive
// cells always touch. A rectangle of cells becomes a set of index ranges along the curve: fewer ranges, fewer
// separate reads from a sorted index.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedSymbolList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class SpaceFillingCurves {
    private SpaceFillingCurves() {}

    // Columns of the encoding table.
    private static final int X_BIT = 0;
    private static final int Y_BIT = 1;
    private static final int Z_DIGIT = 2;
    private static final int H_X = 3;
    private static final int H_Y = 4;
    private static final int H_DIGIT = 5;

    /** Interleave the bits: x's bits go to the even positions, y's to the odd ones. */
    static int zIndex(int x, int y, int order) {
        int z = 0;
        for (int b = 0; b < order; b++) {
            z |= ((x >> b) & 1) << (2 * b);
            z |= ((y >> b) & 1) << (2 * b + 1);
        }
        return z;
    }

    /** The cell with Z index z: de-interleave the bits. */
    static int[] zCell(int z, int order) {
        int x = 0;
        int y = 0;
        for (int b = 0; b < order; b++) {
            x |= ((z >> (2 * b)) & 1) << b;
            y |= ((z >> (2 * b + 1)) & 1) << b;
        }
        return new int[] {x, y};
    }

    /** Turn a quadrant of side s so that the curve inside it starts and ends where the order above needs it. */
    static int[] rotate(int s, int x, int y, int rx, int ry) {
        if (ry == 0) {
            if (rx == 1) {
                x = s - 1 - x;
                y = s - 1 - y;
            }
            return new int[] {y, x};
        }
        return new int[] {x, y};
    }

    /**
     * Pick the quadrant from the top bits, add the cells of the quadrants before it, rotate, and repeat.
     * With a table, each level's bits and digit are shown in its row.
     */
    static int hilbertIndex(int x, int y, int order, TracedGrid table) {
        int n = 1 << order;
        int d = 0;
        int s = n / 2;
        int level = 0;
        while (s > 0) {
            int rx = (x & s) != 0 ? 1 : 0;
            int ry = (y & s) != 0 ? 1 : 0;
            int digit = (3 * rx) ^ ry; // which quarter of the curve, 0 to 3, the cell is in at this level
            if (table != null) {
                table.set(level, H_X, rx);
                table.set(level, H_Y, ry);
                table.set(level, H_DIGIT, digit);
            }
            d += s * s * digit;
            int[] turned = rotate(n, x, y, rx, ry);
            x = turned[0];
            y = turned[1];
            s /= 2;
            level++;
        }
        return d;
    }

    /** The cell with Hilbert index d, built up from the lowest level. */
    static int[] hilbertCell(int d, int order) {
        int n = 1 << order;
        int x = 0;
        int y = 0;
        int t = d;
        for (int s = 1; s < n; s *= 2) {
            int rx = 1 & (t / 2);
            int ry = 1 & (t ^ rx);
            int[] turned = rotate(s, x, y, rx, ry);
            x = turned[0] + s * rx;
            y = turned[1] + s * ry;
            t /= 4;
        }
        return new int[] {x, y};
    }

    private static int[] cell(int d, int order, boolean hilbert) {
        return hilbert ? hilbertCell(d, order) : zCell(d, order);
    }

    /** Draw the curve four cells at a time. Returns how many of its steps jump to a cell that does not touch. */
    static int draw(TracedPlane plane, int order, boolean hilbert) {
        int n = 1 << order;
        List<double[]> cells = new ArrayList<>();
        int jumps = 0;
        for (int d = 0; d < n * n; d++) {
            int[] cell = cell(d, order, hilbert);
            if (!cells.isEmpty()) {
                double[] last = cells.get(cells.size() - 1);
                if (Math.abs(cell[0] - (int) last[0]) + Math.abs(cell[1] - (int) last[1]) > 1) {
                    jumps++;
                }
            }
            cells.add(new double[] {cell[0], cell[1]});
            if (d % 4 == 3 || d == n * n - 1) {
                plane.path("curve", cells, false, "visited");
            }
        }
        return jumps;
    }

    /** Sorted indexes grouped into runs of consecutive numbers. */
    static List<int[]> ranges(List<Integer> indexes) {
        List<int[]> runs = new ArrayList<>();
        for (int d : indexes) {
            if (!runs.isEmpty() && runs.get(runs.size() - 1)[1] == d - 1) {
                runs.get(runs.size() - 1)[1] = d;
            } else {
                runs.add(new int[] {d, d});
            }
        }
        return runs;
    }

    /** Turn the rectangle of cells into ranges along the curve, and draw each range. Returns the number of ranges. */
    static int query(TracedPlane plane, int[] box, int order, boolean hilbert, Tracer t) {
        int x1 = box[0];
        int y1 = box[1];
        int x2 = box[2];
        int y2 = box[3];
        plane.path("query", List.of(new double[] {x1 - 0.5, y1 - 0.5}, new double[] {x2 + 0.5, y1 - 0.5},
                new double[] {x2 + 0.5, y2 + 0.5}, new double[] {x1 - 0.5, y2 + 0.5}), true, "frontier");
        List<Integer> indexes = new ArrayList<>();
        for (int y = y1; y <= y2; y++) {
            for (int x = x1; x <= x2; x++) {
                indexes.add(hilbert ? hilbertIndex(x, y, order, null) : zIndex(x, y, order));
            }
        }
        Collections.sort(indexes);
        TracedSymbolList found = t.symbolList(hilbert ? "Hilbert ranges" : "Z ranges");
        List<int[]> runs = ranges(indexes);
        for (int k = 0; k < runs.size(); k++) {
            int lo = runs.get(k)[0];
            int hi = runs.get(k)[1];
            List<double[]> cells = new ArrayList<>();
            for (int d = lo; d <= hi; d++) {
                int[] cell = cell(d, order, hilbert);
                cells.add(new double[] {cell[0], cell[1]});
            }
            if (cells.size() == 1) {
                double[] only = cells.get(0); // a range of one cell is drawn as a short stroke
                cells = List.of(new double[] {only[0] - 0.25, only[1]}, new double[] {only[0] + 0.25, only[1]});
            }
            plane.path("range " + (k + 1), cells, false, "target");
            found.append(hi > lo ? lo + "-" + hi : Integer.toString(lo));
        }
        return runs.size();
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Curve");
        t.legend("frontier", "Query");
        t.legend("target", "Range read");
        int order = input.get("order").asInt();
        int n = 1 << order;
        int px = input.get("point").get(0).asInt();
        int py = input.get("point").get(1).asInt();
        double top = n - 0.5;
        Json spec = Json.parse("{\"x_min\": -0.5, \"x_max\": " + top + ", \"y_min\": -0.5, \"y_max\": " + top
                + ", \"x_label\": \"x\", \"y_label\": \"y\"}");
        TracedPlane zPlane = t.plane("Z-order", spec);
        TracedPlane hPlane = t.plane("Hilbert", spec);
        t.note("The grid is " + n + " by " + n + ". The Z-order curve visits the cells in the order of their interleaved bits");
        int zJumps = draw(zPlane, order, false);
        t.set("Z jumps", zJumps);
        t.note("The Hilbert curve visits the same cells, turning each quadrant so that every step is to a neighbour");
        int hJumps = draw(hPlane, order, true);
        t.set("Hilbert jumps", hJumps);
        zPlane.add(px, py, "P", "diamond");
        hPlane.add(px, py, "P", "diamond");
        List<String> rows = new ArrayList<>();
        for (int b = order - 1; b >= 0; b--) {
            rows.add("bit " + b);
        }
        TracedGrid table = t.table("encoding", rows,
                List.of("x", "y", "Z digit", "Hilbert x", "Hilbert y", "Hilbert digit"));
        for (int level = 0; level < order; level++) {
            int b = order - 1 - level;
            int xb = (px >> b) & 1;
            int yb = (py >> b) & 1;
            table.set(level, X_BIT, xb);
            table.set(level, Y_BIT, yb);
            table.set(level, Z_DIGIT, 2 * yb + xb);
        }
        int z = zIndex(px, py, order);
        t.set("Z index", z);
        t.note("P = (" + px + ", " + py + "). Its Z index is its digits read top to bottom, two bits each: " + z
                + ". The Hilbert digits come from the same bits after each level's rotation");
        int h = hilbertIndex(px, py, order, table);
        t.set("Hilbert index", h);
        int[] box = input.get("query").asIntArray();
        int zRanges = query(zPlane, box, order, false, t);
        t.set("Z ranges", zRanges);
        int hRanges = query(hPlane, box, order, true, t);
        t.set("Hilbert ranges", hRanges);
        String unit = zRanges == 1 ? "range" : "ranges";
        t.note("The query covers " + (box[2] - box[0] + 1) * (box[3] - box[1] + 1) + " cells. Read from an index sorted "
                + "along the curve, it takes " + zRanges + " " + unit + " on the Z curve and " + hRanges
                + " on the Hilbert curve");
    }
}
