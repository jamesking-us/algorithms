// Scanline polygon fill: paint a polygon row by row, between the edges that cross each row.
//
// An edge table files every edge under the lowest row it reaches. Sweeping up the rows, edges
// join the active edge list when their row comes and leave it after their top. Sorted by where
// they cross the row, the active edges pair up: the pixels between the first and second are
// inside, between the third and fourth, and so on. Each edge's crossing moves by a fixed step
// from one row to the next, kept as an exact fraction in integers.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class ScanlineFill {
    private ScanlineFill() {}

    private static final String LABELS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    /** An edge crosses row y at x = num / dy, and num grows by dx from one row to the next. */
    private static final class Edge {
        final int yMax;
        int num;
        final int dy;
        final int dx;

        Edge(int yMax, int num, int dy, int dx) {
            this.yMax = yMax;
            this.num = num;
            this.dy = dy;
            this.dx = dx;
        }
    }

    /** Edge i of an n-cornered polygon runs from corner i to the next corner, so AB, BC, ..., and back to A. */
    private static String edgeName(int i, int n) {
        return "" + LABELS.charAt(i) + LABELS.charAt((i + 1) % n);
    }

    /** The smallest integer at least a / b, for a >= 0 and b > 0. */
    private static int ceilDiv(int a, int b) {
        return (a + b - 1) / b;
    }

    /** File every edge that is not horizontal under its lowest row. */
    private static List<Edge> buildEdgeTable(TracedBuckets table, int[][] polygon, int yLow) {
        List<Edge> edges = new ArrayList<>();
        int n = polygon.length;
        for (int i = 0; i < n; i++) {
            int xa = polygon[i][0];
            int ya = polygon[i][1];
            int xb = polygon[(i + 1) % n][0];
            int yb = polygon[(i + 1) % n][1];
            if (ya > yb) {
                int x = xa;
                int y = ya;
                xa = xb;
                ya = yb;
                xb = x;
                yb = y;
            }
            edges.add(new Edge(yb, xa * (yb - ya), yb - ya, xb - xa));
            if (ya != yb) {
                table.put(ya - yLow, i, edgeName(i, n));
            }
        }
        return edges;
    }

    /** Does edge a cross the row left of edge b? Ties go to the edge that leans further left, then the first. */
    private static boolean comesBefore(List<Edge> edges, int a, int b) {
        Edge ea = edges.get(a);
        Edge eb = edges.get(b);
        long xa = (long) ea.num * eb.dy;
        long xb = (long) eb.num * ea.dy;
        if (xa != xb) {
            return xa < xb;
        }
        long sa = (long) ea.dx * eb.dy;
        long sb = (long) eb.dx * ea.dy;
        if (sa != sb) {
            return sa < sb;
        }
        return a < b;
    }

    private static int lowest(int[][] polygon) {
        int low = polygon[0][1];
        for (int[] corner : polygon) {
            low = Math.min(low, corner[1]);
        }
        return low;
    }

    private static int highest(int[][] polygon) {
        int high = polygon[0][1];
        for (int[] corner : polygon) {
            high = Math.max(high, corner[1]);
        }
        return high;
    }

    /**
     * Fill the polygon with the even-odd rule. A pixel is filled when its centre is inside, or on a
     * left or bottom edge. Returns the number of pixels filled.
     */
    public static int scanlineFill(TracedGrid pixels, TracedBuckets table, TracedGrid activeEdges, Tracer t, int[][] polygon) {
        int n = polygon.length;
        int yLow = lowest(polygon);
        int yHigh = highest(polygon);
        List<Edge> edges = buildEdgeTable(table, polygon, yLow);
        int[] rows = new int[n]; // each edge's row in the active edges table
        int count = 0;
        for (int i = 0; i < n; i++) {
            rows[i] = edges.get(i).dy != 0 ? count++ : -1;
        }
        List<Integer> active = new ArrayList<>();
        int filled = 0;
        for (int y = yLow; y < yHigh; y++) {
            t.set("y", y);
            // Edges whose lowest row this is join the active list.
            int bucket = y - yLow;
            while (table.size(bucket) > 0) {
                int i = table.peekKey(bucket, 0);
                table.remove(bucket, 0);
                active.add(i);
                Edge e = edges.get(i);
                activeEdges.setReal(rows[i], 0, (double) e.num / e.dy);
                activeEdges.setReal(rows[i], 1, (double) e.dx / e.dy);
                activeEdges.set(rows[i], 2, e.yMax);
            }
            // Keep the list sorted by where each edge crosses this row (insertion sort: it is nearly sorted).
            for (int k = 1; k < active.size(); k++) {
                for (int j = k; j > 0 && comesBefore(edges, active.get(j), active.get(j - 1)); j--) {
                    Collections.swap(active, j, j - 1);
                }
            }
            List<String> order = new ArrayList<>();
            for (int i : active) {
                order.add(edgeName(i, n));
            }
            t.set("active edges", String.join(" ", order));
            // Fill between the first and second crossing, the third and fourth, and so on.
            int r = pixels.rows() - 1 - y;
            for (int k = 0; k + 1 < active.size(); k += 2) {
                Edge left = edges.get(active.get(k));
                Edge right = edges.get(active.get(k + 1));
                activeEdges.mark(rows[active.get(k)], 0, "active");
                activeEdges.mark(rows[active.get(k + 1)], 0, "active");
                for (int x = ceilDiv(left.num, left.dy); x < ceilDiv(right.num, right.dy); x++) {
                    pixels.mark(r, x, "done");
                    filled++;
                }
                activeEdges.mark(rows[active.get(k)], 0, "idle");
                activeEdges.mark(rows[active.get(k + 1)], 0, "idle");
            }
            // Edges whose top is the next row leave; the others step their crossing along.
            List<Integer> still = new ArrayList<>();
            for (int i : active) {
                Edge e = edges.get(i);
                if (e.yMax == y + 1) {
                    activeEdges.clear(rows[i], 0);
                    activeEdges.clear(rows[i], 1);
                    activeEdges.clear(rows[i], 2);
                    activeEdges.mark(rows[i], 0, "rejected");
                } else {
                    e.num += e.dx;
                    activeEdges.setReal(rows[i], 0, (double) e.num / e.dy);
                    still.add(i);
                }
            }
            active = still;
        }
        t.set("filled", filled);
        return filled;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Corner");
        t.legend("done", "Filled");
        t.legend("active", "Span ends");
        t.legend("rejected", "Finished");
        int width = input.get("width").asInt();
        int height = input.get("height").asInt();
        List<Json> corners = input.get("polygon").asList();
        int n = corners.size();
        int[][] polygon = new int[n][];
        for (int i = 0; i < n; i++) {
            polygon[i] = corners.get(i).asIntArray();
        }
        List<String> rowLabels = new ArrayList<>();
        for (int y = height - 1; y >= 0; y--) {
            rowLabels.add(String.valueOf(y));
        }
        List<String> colLabels = new ArrayList<>();
        for (int x = 0; x < width; x++) {
            colLabels.add(String.valueOf(x));
        }
        TracedGrid pixels = t.table("pixels", rowLabels, colLabels);
        for (int[] corner : polygon) {
            pixels.mark(height - 1 - corner[1], corner[0], "target");
        }
        int yLow = lowest(polygon);
        int yHigh = highest(polygon);
        List<String> scanlines = new ArrayList<>();
        for (int y = yLow; y < yHigh; y++) {
            scanlines.add("y=" + y);
        }
        TracedBuckets table = t.buckets("edge table", yHigh - yLow, scanlines);
        List<String> names = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            if (polygon[i][1] != polygon[(i + 1) % n][1]) {
                names.add(edgeName(i, n));
            }
        }
        TracedGrid activeEdges = t.table("active edges", names, List.of("x", "dx/dy", "y max"));
        scanlineFill(pixels, table, activeEdges, t, polygon);
    }
}
