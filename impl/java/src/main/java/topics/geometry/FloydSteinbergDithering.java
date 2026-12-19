// Dithering: show a grey image with black and white pixels only, so that from a distance the greys survive.
//
// Thresholding turns each pixel white if it is at least half grey and black if not, which wipes out every
// shade in between and draws bands. Ordered dithering compares each pixel with its own threshold from a
// repeating 4x4 Bayer matrix, so a grey becomes a fixed pattern with the right share of white. Floyd-Steinberg
// error diffusion goes through the pixels in reading order, rounds each one to black or white, and hands the
// rounding error on to the four neighbours not yet visited: 7/16 to the right, 3/16 below left, 5/16 below and
// 1/16 below right. What one pixel gets wrong, the next ones make up for.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class FloydSteinbergDithering {
    private FloydSteinbergDithering() {}

    private static final int[][] BAYER = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    private static final int[][] SHARES = {{0, 1, 7}, {1, -1, 3}, {1, 0, 5}, {1, 1, 1}}; // (down, right, sixteenths)
    private static final int DETAILED_ROWS = 2; // rows shown pixel by pixel; the rest are shown a row at a time
    private static final double GAP = -0.5; // the shade of the border between the four pictures
    private static final int SHARP = 3; // field samples along each side of a pixel, so that pixels show as blocks

    /** White where the grey is at least one half, black elsewhere. */
    public static double[][] threshold(double[][] grey) {
        double[][] out = new double[grey.length][grey[0].length];
        for (int r = 0; r < grey.length; r++) {
            for (int c = 0; c < grey[0].length; c++) {
                out[r][c] = grey[r][c] >= 0.5 ? 1.0 : 0.0;
            }
        }
        return out;
    }

    /** White where the grey is above the pixel's own threshold from the tiled Bayer matrix. */
    public static double[][] ordered(double[][] grey) {
        double[][] out = new double[grey.length][grey[0].length];
        for (int r = 0; r < grey.length; r++) {
            for (int c = 0; c < grey[0].length; c++) {
                out[r][c] = grey[r][c] > (BAYER[r % 4][c % 4] + 0.5) / 16.0 ? 1.0 : 0.0;
            }
        }
        return out;
    }

    /** Floyd-Steinberg error diffusion in place on the buffer, which starts as the grey image. */
    public static double[][] diffuse(TracedGrid buffer, Tracer t, int h, int w, double[][] shown, Runnable update) {
        double[][] work = new double[h][w];
        for (int r = 0; r < h; r++) {
            for (int c = 0; c < w; c++) {
                work[r][c] = buffer.realValue(r, c);
            }
        }
        double[][] out = new double[h][w];
        for (int r = 0; r < h; r++) {
            boolean detailed = r < DETAILED_ROWS;
            if (r == DETAILED_ROWS) {
                t.note("The other rows go the same way; each is shown when it is done");
            }
            if (!detailed) {
                t.pause();
            }
            for (int c = 0; c < w; c++) {
                double old = work[r][c];
                double now = old >= 0.5 ? 1.0 : 0.0;
                double error = old - now;
                out[r][c] = now;
                buffer.setReal(r, c, now);
                buffer.mark(r, c, now == 1.0 ? "visited" : "done");
                for (int[] share : SHARES) {
                    int nr = r + share[0];
                    int nc = c + share[1];
                    if (nr < h && 0 <= nc && nc < w) {
                        work[nr][nc] += error * share[2] / 16.0;
                        buffer.setReal(nr, nc, work[nr][nc]);
                    }
                }
            }
            if (!detailed) {
                t.resume();
                for (int c = 0; c < w; c++) {
                    buffer.setReal(r, c, out[r][c]);
                    buffer.mark(r, c, out[r][c] == 1.0 ? "visited" : "done");
                }
            }
            for (int c = 0; c < w; c++) {
                shown[r][c] = out[r][c];
            }
            update.run();
        }
        return out;
    }

    /** The share of white pixels, in percent, rounded down. */
    public static int whiteShare(double[][] picture) {
        int white = 0;
        for (double[] row : picture) {
            for (double v : row) {
                if (v == 1.0) {
                    white++;
                }
            }
        }
        return white * 100 / (picture.length * picture[0].length);
    }

    /** The average grey, in percent of white, rounded down. */
    public static int whiteShareOfGrey(double[][] grey) {
        double total = 0.0;
        for (double[] row : grey) {
            for (double v : row) {
                total += v;
            }
        }
        return (int) (total * 100.0 / (grey.length * grey[0].length));
    }

    private static String quotedNumbers(int count) {
        List<String> out = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            out.add("\"" + k + "\"");
        }
        return "[" + String.join(",", out) + "]";
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "White");
        t.legend("done", "Black");
        int levels = input.get("levels").asInt();
        List<Json> rows = input.get("image").asList();
        int h = rows.size();
        int w = rows.get(0).size();
        double[][] grey = new double[h][w];
        for (int r = 0; r < h; r++) {
            for (int c = 0; c < w; c++) {
                grey[r][c] = (double) rows.get(r).get(c).asInt() / levels;
            }
        }
        // Four pictures in a square: grey and thresholded on top, ordered and diffused below, with a border
        // between them and a row above each pair for its name.
        double[][][] quadrants = new double[4][][];
        quadrants[0] = grey;
        for (int q = 1; q < 4; q++) {
            quadrants[q] = new double[h][w];
            for (double[] row : quadrants[q]) {
                java.util.Arrays.fill(row, GAP);
            }
        }
        TracedPlane mosaic = t.plane("pictures", Json.parse("{\"x_min\":-0.5,\"x_max\":" + (2 * w + 0.5)
                + ",\"y_min\":-0.5,\"y_max\":" + (2 * h + 1.5) + "}"));

        Runnable update = () -> mosaic.setField(SHARP * (2 * w + 1), SHARP * (2 * h + 2), (x, y) -> {
            int c = Math.min(2 * w, (int) (x + 0.5));
            int row = Math.min(2 * h + 1, (int) (y + 0.5));
            if (c == w || row == h || row == 2 * h + 1) {
                return GAP;
            }
            double[][] picture = quadrants[(row > h ? 0 : 2) + (c > w ? 1 : 0)];
            double value = picture[row > h ? 2 * h - row : h - 1 - row][c > w ? c - w - 1 : c];
            return value > 0.0 ? (int) (value * 100.0 + 0.5) / 100.0 : value; // to two places, for display
        }, false, GAP, 1.0);

        String[] names = {"grey", "threshold", "Bayer 4x4", "error diffusion"};
        for (int k = 0; k < names.length; k++) {
            mosaic.add((w + 1) * (k % 2) + (w - 1) / 2.0, k < 2 ? 2 * h + 1 : h, names[k], "diamond");
        }
        update.run();
        t.set("grey", whiteShareOfGrey(grey));

        quadrants[1] = threshold(grey);
        update.run();
        t.set("threshold", whiteShare(quadrants[1]));
        t.note("Threshold at one half: every shade becomes black or white, and the steps between them are lost");

        quadrants[2] = ordered(grey);
        update.run();
        t.set("Bayer", whiteShare(quadrants[2]));
        t.note("Ordered dithering: each pixel has its own threshold from the 4x4 Bayer matrix");

        t.note("Error diffusion: round each pixel and pass the error on, 7/16 right, 3/16, 5/16 and 1/16 below");
        List<String> lines = new ArrayList<>();
        for (double[] row : grey) {
            List<String> cells = new ArrayList<>();
            for (double v : row) {
                cells.add(Double.toString(v));
            }
            lines.add("[" + String.join(",", cells) + "]");
        }
        TracedGrid buffer = t.grid("buffer", Json.parse("{\"values\":[" + String.join(",", lines) + "],\"row_labels\":"
                + quotedNumbers(h) + ",\"col_labels\":" + quotedNumbers(w) + "}"));
        double[][] out = diffuse(buffer, t, h, w, quadrants[3], update);
        t.set("diffusion", whiteShare(out));
    }
}
