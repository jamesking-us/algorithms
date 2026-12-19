// Edge detection (Canny) and the Hough transform on a small grey image.
//
// Canny: blur the image a little, so that single noisy pixels do not look like edges; measure the gradient
// at every pixel with the Sobel filters; keep only pixels whose gradient is at least as strong as both
// neighbours across the edge (non-maximum suppression), which thins every edge to one pixel; then call a
// pixel strong above the high threshold and weak above the low one, and keep a weak pixel only if a chain of
// weak pixels joins it to a strong one (hysteresis). Hough: every edge pixel votes for each line through it,
// written as x cos(theta) + y sin(theta) = rho; lines that many pixels lie on collect many votes.
package topics.geometry;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.List;

public final class EdgeDetection {
    private EdgeDetection() {}

    private static final int[][] GAUSS = {{1, 2, 1}, {2, 4, 2}, {1, 2, 1}}; // weights out of 16
    private static final int[][] SOBEL_X = {{-1, 0, 1}, {-2, 0, 2}, {-1, 0, 1}};
    private static final int[][] SOBEL_Y = {{-1, -2, -1}, {0, 0, 0}, {1, 2, 1}};
    private static final double TAN_22_5 = 0.41421356237309503; // below this slope the gradient counts as horizontal
    private static final double TAN_67_5 = 2.414213562373095; // above this it counts as vertical
    private static final int ANGLES = 12; // theta = 0, 15, ..., 165 degrees
    private static final int STEP = 15;
    private static final int SHARP = 3; // field samples along each side of a pixel, so that pixels show as blocks
    private static final double[] COS = new double[ANGLES];
    private static final double[] SIN = new double[ANGLES];

    static {
        for (int k = 0; k < ANGLES; k++) {
            COS[k] = Fmath.cos(k * Fmath.PI / ANGLES);
            SIN[k] = Fmath.sin(k * Fmath.PI / ANGLES);
        }
    }

    /** Newton's method from above: each step lands nearer the root, until it stops getting smaller. */
    public static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double r = x > 1.0 ? x : 1.0;
        while (true) {
            double next = 0.5 * (r + x / r);
            if (next >= r) {
                return r;
            }
            r = next;
        }
    }

    /** A value that is never negative, rounded to one decimal place for display. */
    private static double tenths(double value) {
        return (int) (value * 10.0 + 0.5) / 10.0;
    }

    /** The image filtered with a 3x3 kernel, divided by scale. The outermost pixels are copied (blur) or 0. */
    public static double[][] filtered(double[][] image, int[][] kernel, double scale) {
        int h = image.length;
        int w = image[0].length;
        double[][] out = new double[h][w];
        for (int r = 0; r < h; r++) {
            for (int c = 0; c < w; c++) {
                out[r][c] = scale > 1.0 ? image[r][c] : 0.0;
            }
        }
        for (int r = 1; r < h - 1; r++) {
            for (int c = 1; c < w - 1; c++) {
                double total = 0.0;
                for (int i = 0; i < 3; i++) {
                    for (int j = 0; j < 3; j++) {
                        total += kernel[i][j] * image[r - 1 + i][c - 1 + j];
                    }
                }
                out[r][c] = total / scale;
            }
        }
        return out;
    }

    /** The step (dr, dc) to the neighbour across the edge, along the gradient, rounded to one of four directions. */
    private static int[] across(double gx, double gy) {
        double ax = Math.abs(gx);
        double ay = Math.abs(gy);
        if (ay <= TAN_22_5 * ax) {
            return new int[] {0, 1}; // the gradient runs left to right: the edge is vertical
        }
        if (ay >= TAN_67_5 * ax) {
            return new int[] {1, 0}; // the gradient runs up and down: the edge is horizontal
        }
        return gx * gy > 0.0 ? new int[] {1, 1} : new int[] {1, -1};
    }

    /**
     * Non-maximum suppression: keep a pixel only where its gradient is at least as strong as both neighbours
     * across the edge (strictly stronger than the one before, so that a two-pixel ridge keeps one pixel).
     */
    public static double[][] thin(double[][] magnitude, double[][] gx, double[][] gy) {
        int h = magnitude.length;
        int w = magnitude[0].length;
        double[][] out = new double[h][w];
        for (int r = 1; r < h - 1; r++) {
            for (int c = 1; c < w - 1; c++) {
                int[] step = across(gx[r][c], gy[r][c]);
                int dr = step[0];
                int dc = step[1];
                double m = magnitude[r][c];
                if (m > magnitude[r - dr][c - dc] && m >= magnitude[r + dr][c + dc]) {
                    out[r][c] = m;
                }
            }
        }
        return out;
    }

    /** Find strong and weak pixels and keep the weak ones joined to a strong one. Returns the edge pixels. */
    public static List<int[]> hysteresis(TracedPlane picture, double[][] thinned, double low, double high, Tracer t) {
        int h = thinned.length;
        int w = thinned[0].length;
        int[][] point = new int[h][w];
        List<Integer> strong = new ArrayList<>();
        List<Integer> weak = new ArrayList<>();
        for (int r = 0; r < h; r++) {
            for (int c = 0; c < w; c++) {
                point[r][c] = -1;
                if (thinned[r][c] >= low) {
                    point[r][c] = picture.add(c, h - 1 - r);
                    (thinned[r][c] >= high ? strong : weak).add(point[r][c]);
                }
            }
        }
        picture.markAll(strong, "done");
        picture.markAll(weak, "frontier");
        t.set("strong", strong.size());
        t.set("weak", weak.size());
        t.note("Keep each weak pixel that a chain of weak pixels joins to a strong one");
        boolean[][] kept = new boolean[h][w];
        ArrayDeque<int[]> queue = new ArrayDeque<>();
        for (int r = 0; r < h; r++) {
            for (int c = 0; c < w; c++) {
                kept[r][c] = thinned[r][c] >= high;
                if (kept[r][c]) {
                    queue.add(new int[] {r, c});
                }
            }
        }
        while (!queue.isEmpty()) {
            int[] cell = queue.poll();
            for (int dr = -1; dr <= 1; dr++) {
                for (int dc = -1; dc <= 1; dc++) {
                    int nr = cell[0] + dr;
                    int nc = cell[1] + dc;
                    if (0 <= nr && nr < h && 0 <= nc && nc < w && point[nr][nc] >= 0 && !kept[nr][nc]) {
                        kept[nr][nc] = true;
                        picture.mark(point[nr][nc], "done");
                        queue.add(new int[] {nr, nc});
                    }
                }
            }
        }
        List<Integer> lonely = new ArrayList<>();
        List<int[]> edges = new ArrayList<>();
        for (int r = 0; r < h; r++) {
            for (int c = 0; c < w; c++) {
                if (point[r][c] < 0) {
                    continue;
                }
                if (kept[r][c]) {
                    edges.add(new int[] {r, c});
                } else {
                    lonely.add(point[r][c]);
                }
            }
        }
        if (!lonely.isEmpty()) {
            picture.markAll(lonely, "rejected");
            picture.removeAll(lonely);
        }
        t.set("edge pixels", strong.size() + weak.size() - lonely.size());
        return edges;
    }

    /** The smallest whole number at least as large as the image's diagonal: no rho is larger. */
    private static int reach(int h, int w) {
        int d = 0;
        while (d * d < (w - 1) * (w - 1) + (h - 1) * (h - 1)) {
            d++;
        }
        return d;
    }

    /** Every edge pixel votes once for each angle. Returns the accumulator, indexed [angle][rho + w - 1]. */
    public static int[][] hough(TracedPlane votes, List<int[]> edges, int h, int w, Tracer t) {
        int lowest = 1 - w; // x cos(theta) + y sin(theta) is never below -(w - 1), since sin(theta) >= 0
        int bins = reach(h, w) - lowest + 1;
        int[][] acc = new int[ANGLES][bins];
        for (int n = 0; n < edges.size(); n++) {
            int r = edges.get(n)[0];
            int c = edges.get(n)[1];
            double x = c;
            double y = h - 1 - r;
            for (int k = 0; k < ANGLES; k++) {
                double rho = x * COS[k] + y * SIN[k];
                acc[k][(int) Math.floor(rho + 0.5) - lowest] += 1;
            }
            if (n + 1 == edges.size() || edges.get(n + 1)[0] != r) { // show the votes after each row of the image
                votes.setField(ANGLES, bins, (a, p) -> acc[(int) (a + 0.5) / STEP][(int) (p - lowest + 0.5)], false, 0, h);
                t.set("votes cast", (n + 1) * ANGLES);
            }
        }
        return acc;
    }

    /**
     * Up to `count` (angle, rho bin) cells with the most votes, at least `least`, none next to one already
     * taken (the angle wraps round). Ties go to the smaller angle, then the smaller rho.
     */
    public static List<int[]> strongest(int[][] acc, int count, int least) {
        List<int[]> taken = new ArrayList<>();
        for (int n = 0; n < count; n++) {
            int[] pick = null;
            int most = least - 1;
            for (int k = 0; k < ANGLES; k++) {
                for (int b = 0; b < acc[k].length; b++) {
                    boolean near = false;
                    for (int[] cell : taken) {
                        int dk = (k - cell[0] + ANGLES) % ANGLES;
                        if ((dk <= 1 || dk == ANGLES - 1) && Math.abs(b - cell[1]) <= 1) {
                            near = true;
                        }
                    }
                    if (acc[k][b] > most && !near) {
                        pick = new int[] {k, b};
                        most = acc[k][b];
                    }
                }
            }
            if (pick == null) {
                break;
            }
            taken.add(pick);
        }
        return taken;
    }

    private static void show(TracedPlane picture, double[][] a, double hi) {
        int h = a.length;
        int w = a[0].length;
        picture.setField(SHARP * w, SHARP * h,
                (x, y) -> tenths(a[h - 1 - Math.min(h - 1, (int) (y + 0.5))][Math.min(w - 1, (int) (x + 0.5))]),
                false, 0, hi);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Edge");
        t.legend("frontier", "Weak, not yet joined");
        t.legend("rejected", "Weak, alone");
        t.legend("target", "Line found");
        List<Json> rows = input.get("image").asList();
        int h = rows.size();
        int w = rows.get(0).size();
        double[][] image = new double[h][w];
        for (int r = 0; r < h; r++) {
            for (int c = 0; c < w; c++) {
                image[r][c] = rows.get(r).get(c).asDouble();
            }
        }
        if (input.has("noise") && input.get("noise").asInt() > 0) {
            Prng prng = new Prng(input.get("seed").asLong());
            int spread = input.get("noise").asInt();
            for (int r = 0; r < h; r++) {
                for (int c = 0; c < w; c++) {
                    double shaken = image[r][c] + prng.nextInt(2 * spread + 1) - spread;
                    image[r][c] = Math.min(9, Math.max(0, (int) shaken));
                }
            }
        }
        TracedPlane picture = t.plane("picture", Json.parse("{\"x_min\":-0.5,\"x_max\":" + (w - 0.5)
                + ",\"y_min\":-0.5,\"y_max\":" + (h - 0.5) + "}"));
        TracedPlane votes = t.plane("votes", Json.parse("{\"x_min\":0,\"x_max\":" + ((ANGLES - 1) * STEP)
                + ",\"y_min\":" + (1 - w) + ",\"y_max\":" + reach(h, w)
                + ",\"x_label\":\"theta (degrees)\",\"y_label\":\"rho\"}"));

        show(picture, image, 9);
        t.note("Blur with weights 1 2 1 / 2 4 2 / 1 2 1, out of 16, so that single noisy pixels count for less");
        double[][] blurred = filtered(image, GAUSS, 16.0);
        show(picture, blurred, 9);
        double[][] gx = filtered(blurred, SOBEL_X, 1.0);
        double[][] gy = filtered(blurred, SOBEL_Y, 1.0);
        double[][] magnitude = new double[h][w];
        for (int r = 0; r < h; r++) {
            for (int c = 0; c < w; c++) {
                magnitude[r][c] = squareRoot(gx[r][c] * gx[r][c] + gy[r][c] * gy[r][c]);
            }
        }
        t.note("Sobel: the gradient's strength at each pixel");
        show(picture, magnitude, 36);
        t.note("Keep only pixels at least as strong as both neighbours across the edge");
        double[][] thinned = thin(magnitude, gx, gy);
        show(picture, thinned, 36);
        int low = input.get("low").asInt();
        int high = input.get("high").asInt();
        t.set("low", low);
        t.set("high", high);
        List<int[]> edges = hysteresis(picture, thinned, low, high, t);
        show(picture, image, 9);

        t.note("Hough: each edge pixel votes for every line through it, one per angle");
        int[][] acc = hough(votes, edges, h, w, t);
        for (int[] cell : strongest(acc, input.get("lines").asInt(), input.get("votes").asInt())) {
            int k = cell[0];
            int b = cell[1];
            int rho = b + 1 - w;
            int found = votes.add(k * STEP, rho, acc[k][b] + " votes", "diamond");
            votes.mark(found, "target");
            List<double[]> ends;
            if (Math.abs(SIN[k]) >= Math.abs(COS[k])) { // closer to horizontal: run across from left to right
                ends = List.of(new double[] {-0.5, (rho + 0.5 * COS[k]) / SIN[k]},
                        new double[] {w - 0.5, (rho - (w - 0.5) * COS[k]) / SIN[k]});
            } else {
                ends = List.of(new double[] {(rho + 0.5 * SIN[k]) / COS[k], -0.5},
                        new double[] {(rho - (h - 0.5) * SIN[k]) / COS[k], h - 0.5});
            }
            picture.path("theta " + (k * STEP) + ", rho " + rho, ends, false, "target");
        }
    }
}
