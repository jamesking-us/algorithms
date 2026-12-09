// The diamond-square algorithm: a random landscape on a (2^k + 1) by (2^k + 1) grid of heights, coarse to fine.
//
// Start with the four corners. Then, while the squares are bigger than one cell, halve them in two steps. The
// diamond step sets the middle of every square to the average of its four corners plus a random offset. The square
// step sets the middle of every edge to the average of the points above, right, below and left of it (three on the
// border of the grid) plus a random offset. Every pass the offsets shrink by the roughness factor, so big hills come
// first and small bumps last.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class DiamondSquare {
    private DiamondSquare() {}

    private static final int[][] AROUND = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}}; // above, right, below, left

    /** A random number between -amplitude and amplitude. */
    static double offset(double amplitude, Prng prng) {
        return (2.0 * prng.nextDouble() - 1.0) * amplitude;
    }

    /** The middle of every step-by-step square: the average of its corners plus an offset. */
    static void diamondStep(TracedGrid heights, double[][] h, int step, double amplitude, Prng prng) {
        int n = h.length;
        int half = step / 2;
        for (int r = half; r < n; r += step) {
            for (int c = half; c < n; c += step) {
                double average = (h[r - half][c - half] + h[r - half][c + half] + h[r + half][c + half]
                        + h[r + half][c - half]) / 4.0;
                h[r][c] = average + offset(amplitude, prng);
                heights.setReal(r, c, h[r][c]);
                heights.mark(r, c, "frontier");
            }
        }
    }

    /** The middle of every edge: the average of the points half a step away that exist, plus an offset. */
    static void squareStep(TracedGrid heights, double[][] h, int step, double amplitude, Prng prng) {
        int n = h.length;
        int half = step / 2;
        for (int r = 0; r < n; r += half) {
            for (int c = (r + half) % step; c < n; c += step) {
                double total = 0.0;
                int count = 0;
                for (int[] around : AROUND) {
                    int nr = r + around[0] * half;
                    int nc = c + around[1] * half;
                    if (nr >= 0 && nr < n && nc >= 0 && nc < n) {
                        total += h[nr][nc];
                        count++;
                    }
                }
                h[r][c] = total / count + offset(amplitude, prng);
                heights.setReal(r, c, h[r][c]);
            }
        }
    }

    /**
     * Draw the heights known so far, every {@code step}th row and column, as a landscape. Row 0 of the grid is the
     * far edge of the plane.
     */
    static void showLandscape(TracedPlane plane, double[][] h, int step) {
        int n = h.length;
        int points = (n - 1) / step + 1;
        plane.setField(points, points, (x, y) -> h[n - 1 - (int) y][(int) x], true);
    }

    /** Fill in every height, pass by pass. */
    static void diamondSquare(TracedGrid heights, TracedPlane plane, Tracer t, double[][] h, double amplitude,
                              double roughness, Prng prng) {
        int n = h.length;
        int step = n - 1;
        showLandscape(plane, h, step);
        while (step > 1) {
            t.set("step", step);
            t.set("offsets up to", amplitude);
            diamondStep(heights, h, step, amplitude, prng);
            squareStep(heights, h, step, amplitude, prng);
            step /= 2;
            amplitude *= roughness;
            showLandscape(plane, h, step);
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Corner");
        t.legend("frontier", "Set by a diamond step");
        int n = input.get("size").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            labels.add(String.valueOf(k));
        }
        TracedGrid heights = t.table("heights", labels, labels);
        TracedPlane plane = t.plane("landscape", Json.parse("{\"x_min\": 0, \"x_max\": " + (n - 1)
                + ", \"y_min\": 0, \"y_max\": " + (n - 1) + "}"));
        double[][] h = new double[n][n];
        int[][] corners = {{0, 0}, {0, n - 1}, {n - 1, n - 1}, {n - 1, 0}};
        for (int k = 0; k < 4; k++) {
            int r = corners[k][0];
            int c = corners[k][1];
            h[r][c] = input.get("corners").get(k).asDouble();
            heights.setReal(r, c, h[r][c]);
            heights.mark(r, c, "done");
        }
        double roughness = input.get("roughness").asDouble();
        t.set("roughness", roughness);
        diamondSquare(heights, plane, t, h, input.get("amplitude").asDouble(), roughness, prng);
    }
}
