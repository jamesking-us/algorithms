// Perlin noise: smooth random-looking values from random gradients fixed at the points of a lattice.
//
// Each lattice point gets a random gradient: a slope in one dimension, a unit vector in two. The
// noise at a point between lattice points blends what the gradients of the surrounding lattice
// points predict for it, weighting them with the fade curve 6u^5 - 15u^4 + 10u^3, which is flat at
// both ends so that the pieces join without kinks. The noise is 0 at every lattice point. Adding
// octaves, copies at double the frequency and half the amplitude, gives finer detail.
package topics.simulation;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PerlinNoise {
    private PerlinNoise() {}

    private static final double TAU = 6.283185307179586;

    /** 6u^5 - 15u^4 + 10u^3: 0 at 0 and 1 at 1, with zero slope and curvature at both ends. */
    static double fade(double u) {
        return u * u * u * (u * (u * 6.0 - 15.0) + 10.0);
    }

    /** Noise at x, from 0 to the number of cells: blend the lines through the two nearest lattice points. */
    static double noise1d(double[] gradients, double x, boolean smooth) {
        int i = Math.min((int) x, gradients.length - 2);
        double u = x - i;
        double left = gradients[i] * u; // what the gradient at i predicts for x
        double right = gradients[i + 1] * (u - 1.0); // what the gradient at i + 1 predicts
        double weight = smooth ? fade(u) : u;
        return left + weight * (right - left);
    }

    /** Noise at (x, y): each corner of the cell contributes its gradient's dot product with the offset to the point. */
    static double noise2d(double[][][] gradients, double x, double y) {
        int cells = gradients.length - 1;
        int i = Math.min((int) x, cells - 1);
        int j = Math.min((int) y, cells - 1);
        double u = x - i;
        double v = y - j;
        double[] g = gradients[j][i];
        double corner00 = g[0] * u + g[1] * v;
        g = gradients[j][i + 1];
        double corner10 = g[0] * (u - 1.0) + g[1] * v;
        g = gradients[j + 1][i];
        double corner01 = g[0] * u + g[1] * (v - 1.0);
        g = gradients[j + 1][i + 1];
        double corner11 = g[0] * (u - 1.0) + g[1] * (v - 1.0);
        double fu = fade(u);
        double fv = fade(v);
        double bottom = corner00 + fu * (corner10 - corner00);
        double top = corner01 + fu * (corner11 - corner01);
        return bottom + fv * (top - bottom);
    }

    /**
     * Sample the sum of the octaves {@code samples} times per cell. Octave k has 2^k times as many cells and half the
     * amplitude of octave k - 1. Returns the samples.
     */
    static List<Double> perlin1d(TracedPlane plane, TracedPlot chart, List<double[]> octaves, int samples, boolean smooth) {
        double[] gradients = octaves.get(0);
        int cells = gradients.length - 1;
        for (int i = 0; i <= cells; i++) {
            plane.path("gradient " + i, List.of(new double[] {i - 0.25, -0.25 * gradients[i]},
                    new double[] {i + 0.25, 0.25 * gradients[i]}), false, "visited");
        }
        List<Double> values = new ArrayList<>();
        for (int s = 0; s <= cells * samples; s++) {
            double x = (double) s / samples;
            if (s % samples == 0 && s < cells * samples) {
                int i = s / samples; // a new cell: show the two lines the noise blends across it
                plane.path("left line", List.of(new double[] {i, 0.0}, new double[] {i + 1.0, gradients[i]}), false, "frontier");
                plane.path("right line", List.of(new double[] {i, -gradients[i + 1]}, new double[] {i + 1.0, 0.0}), false, "pivot");
            }
            double total = 0.0;
            double amplitude = 1.0;
            double frequency = 1.0;
            for (int k = 0; k < octaves.size(); k++) {
                double value = amplitude * noise1d(octaves.get(k), x * frequency, smooth);
                if (chart != null) {
                    chart.add("octave " + (k + 1), x, value);
                }
                total += value;
                amplitude *= 0.5;
                frequency *= 2.0;
            }
            plane.extend("noise", x, total);
            values.add(total);
        }
        plane.path("left line", List.of(), false, null);
        plane.path("right line", List.of(), false, null);
        return values;
    }

    /**
     * Fill the table with the noise at the centres of {@code samples} by {@code samples} squares in every cell, then
     * colour the whole plane.
     */
    static void perlin2d(TracedPlane plane, TracedGrid table, double[][][] gradients, int samples) {
        int cells = gradients.length - 1;
        for (int j = 0; j <= cells; j++) {
            for (int i = 0; i <= cells; i++) {
                double[] g = gradients[j][i];
                plane.add(i, j);
                plane.path("gradient " + i + "," + j, List.of(new double[] {i, j},
                        new double[] {i + 0.4 * g[0], j + 0.4 * g[1]}), false, "visited");
            }
        }
        int n = cells * samples;
        int probe = plane.add(0.0, 0.0, "sample", "diamond");
        for (int r = 0; r < n; r++) {
            double y = (double) (2 * (n - 1 - r) + 1) / (2 * samples); // the table's top row is the top of the plane
            for (int c = 0; c < n; c++) {
                double x = (double) (2 * c + 1) / (2 * samples);
                plane.move(probe, x, y);
                table.setReal(r, c, noise2d(gradients, x, y));
            }
        }
        plane.remove(probe);
        plane.setField(4 * cells + 1, 4 * cells + 1, (x, y) -> noise2d(gradients, x, y), false);
    }

    /** k / samples written out, 5 / 2 as "2.5" and 4 / 2 as "2". {@code samples} must divide 100. */
    private static String label(int k, int samples) {
        int whole = k / samples;
        int hundredths = k % samples * 100 / samples;
        if (hundredths == 0) {
            return String.valueOf(whole);
        }
        String text = whole + "." + hundredths / 10 + hundredths % 10;
        while (text.endsWith("0")) {
            text = text.substring(0, text.length() - 1);
        }
        return text;
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Gradient");
        t.legend("frontier", "Line of the left gradient");
        t.legend("pivot", "Line of the right gradient");
        Prng prng = new Prng(input.get("seed").asLong());
        int cells = input.get("cells").asInt();
        int samples = input.get("samples").asInt();
        if (input.get("dimensions").asInt() == 1) {
            TracedPlane plane = t.plane("noise", Json.parse("{\"x_min\": 0, \"x_max\": " + cells
                    + ", \"y_min\": -1, \"y_max\": 1, \"x_label\": \"x\", \"y_label\": \"noise\"}"));
            int count = input.get("octaves").asInt();
            List<double[]> octaves = new ArrayList<>();
            for (int k = 0; k < count; k++) {
                double[] gradients = new double[(cells << k) + 1];
                for (int i = 0; i < gradients.length; i++) {
                    gradients[i] = 2.0 * prng.nextDouble() - 1.0;
                }
                octaves.add(gradients);
            }
            TracedPlot chart = null;
            if (count > 1) {
                List<String> series = new ArrayList<>();
                for (int k = 1; k <= count; k++) {
                    series.add("octave " + k);
                }
                chart = t.plot("octaves", series, "x", "noise");
            }
            perlin1d(plane, chart, octaves, samples, input.get("smooth").asBoolean());
        } else {
            TracedPlane plane = t.plane("noise", Json.parse("{\"x_min\": 0, \"x_max\": " + cells
                    + ", \"y_min\": 0, \"y_max\": " + cells + "}"));
            double[][][] gradients = new double[cells + 1][cells + 1][];
            for (int j = 0; j <= cells; j++) {
                for (int i = 0; i <= cells; i++) {
                    double angle = TAU * prng.nextDouble();
                    gradients[j][i] = new double[] {Fmath.cos(angle), Fmath.sin(angle)};
                }
            }
            int n = cells * samples;
            List<String> rows = new ArrayList<>();
            List<String> cols = new ArrayList<>();
            for (int r = 0; r < n; r++) {
                rows.add(label(2 * (n - 1 - r) + 1, 2 * samples));
            }
            for (int c = 0; c < n; c++) {
                cols.add(label(2 * c + 1, 2 * samples));
            }
            TracedGrid table = t.table("samples", rows, cols);
            perlin2d(plane, table, gradients, samples);
        }
    }
}
