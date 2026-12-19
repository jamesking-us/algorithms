// Seam carving: make an image narrower by removing, one at a time, the connected top-to-bottom path of
// pixels that carries the least energy.
//
// The energy of a pixel is how much the image changes across it: the difference between its left and right
// neighbours plus the difference between the ones above and below. A vertical seam takes one pixel from each
// row, each within one column of the one above. cost[r][c], the least energy of a seam from the top row down
// to pixel (r, c), is its own energy plus the smallest of the three costs above it. The cheapest cell of the
// bottom row ends the best seam; following the choices back up gives the seam, and every row closes the gap.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class SeamCarving {
    private SeamCarving() {}

    private static final int GONE = 0; // the grey level shown where removed columns used to be
    private static final int SHARP = 3; // field samples along each side of a pixel, so that pixels show as blocks

    /** How much the image changes across pixel (r, c); at an edge the pixel stands in for its missing neighbour. */
    public static int energy(List<List<Integer>> image, int r, int c) {
        int h = image.size();
        int w = image.get(0).size();
        int left = image.get(r).get(Math.max(c - 1, 0));
        int right = image.get(r).get(Math.min(c + 1, w - 1));
        int up = image.get(Math.max(r - 1, 0)).get(c);
        int down = image.get(Math.min(r + 1, h - 1)).get(c);
        return Math.abs(right - left) + Math.abs(down - up);
    }

    /** The column, of c - 1, c and c + 1 in the row above, with the least cost. Ties go to c, then to the left. */
    private static int above(TracedGrid cost, int r, int c, int w) {
        int best = c;
        if (c > 0 && cost.value(r - 1, c - 1) < cost.value(r - 1, best)) {
            best = c - 1;
        }
        if (c + 1 < w && cost.value(r - 1, c + 1) < cost.value(r - 1, best)) {
            best = c + 1;
        }
        return best;
    }

    /** Fill the cost table for the current width and return the cheapest seam's column in every row. */
    public static int[] findSeam(List<List<Integer>> energies, TracedGrid cost) {
        int h = energies.size();
        int w = energies.get(0).size();
        for (int c = 0; c < w; c++) {
            cost.set(0, c, energies.get(0).get(c));
        }
        for (int r = 1; r < h; r++) {
            for (int c = 0; c < w; c++) {
                cost.set(r, c, energies.get(r).get(c) + cost.value(r - 1, above(cost, r, c, w)));
            }
        }
        int end = 0;
        for (int c = 1; c < w; c++) {
            if (cost.value(h - 1, c) < cost.value(h - 1, end)) {
                end = c;
            }
        }
        int[] seam = new int[h];
        seam[h - 1] = end;
        for (int r = h - 1; r > 0; r--) {
            seam[r - 1] = above(cost, r, seam[r], w);
        }
        return seam;
    }

    /** Colour the plane with the image, row 0 along the top, each pixel a square block; removed columns show as GONE. */
    private static void show(TracedPlane plane, List<List<Integer>> image, int width, int hi) {
        int h = image.size();
        int w = image.get(0).size();
        plane.setField(SHARP * width, SHARP * h, (x, y) -> {
            int r = h - 1 - Math.min(h - 1, (int) (y + 0.5));
            int c = Math.min(width - 1, (int) (x + 0.5));
            return c < w ? image.get(r).get(c) : GONE;
        }, false, 0, hi);
    }

    private static List<List<Integer>> energies(List<List<Integer>> image) {
        List<List<Integer>> energies = new ArrayList<>();
        for (int r = 0; r < image.size(); r++) {
            List<Integer> row = new ArrayList<>();
            for (int c = 0; c < image.get(0).size(); c++) {
                row.add(energy(image, r, c));
            }
            energies.add(row);
        }
        return energies;
    }

    private static List<double[]> points(double... xy) {
        List<double[]> out = new ArrayList<>();
        for (int k = 0; k < xy.length; k += 2) {
            out.add(new double[] {xy[k], xy[k + 1]});
        }
        return out;
    }

    /** Remove `seams` seams from the image, showing each. Returns, for every row, the original columns removed. */
    public static List<List<Integer>> seamCarving(List<List<Integer>> image, int seams, TracedPlane picture,
            TracedPlane heat, TracedGrid cost, Tracer t) {
        int h = image.size();
        int width = image.get(0).size();
        List<List<Integer>> original = new ArrayList<>(); // where each remaining pixel started
        List<List<Integer>> removed = new ArrayList<>();
        for (int r = 0; r < h; r++) {
            List<Integer> row = new ArrayList<>();
            for (int c = 0; c < width; c++) {
                row.add(c);
            }
            original.add(row);
            removed.add(new ArrayList<>());
        }
        int hottest = 0;
        for (int k = 1; k <= seams; k++) {
            int w = image.get(0).size();
            List<List<Integer>> energies = energies(image);
            if (k == 1) {
                hottest = energies.get(0).get(0);
                for (List<Integer> row : energies) {
                    for (int e : row) {
                        hottest = Math.max(hottest, e);
                    }
                }
            }
            show(heat, energies, width, hottest);
            int[] seam = findSeam(energies, cost);
            for (int r = 0; r < h; r++) {
                cost.mark(r, seam[r], "path");
            }
            List<double[]> line = new ArrayList<>();
            for (int r = 0; r < h; r++) {
                line.add(new double[] {seam[r], h - 1 - r});
            }
            heat.path("seam", line, false, "path");
            picture.path("seam", line, false, "path");
            int total = cost.value(h - 1, seam[h - 1]);
            t.set("seam energy", total);
            t.note("Seam " + k + " costs " + total + ": remove its pixel from every row");
            for (int r = 0; r < h; r++) {
                removed.get(r).add(original.get(r).get(seam[r]));
                image.get(r).remove(seam[r]);
                original.get(r).remove(seam[r]);
                cost.mark(r, seam[r], "idle");
                cost.clear(r, w - 1);
            }
            picture.path("seam", List.of(), false, null);
            heat.path("seam", List.of(), false, null);
            show(picture, image, width, 9);
            picture.path("removed", points(w - 1.5, -0.5, width - 0.5, -0.5, width - 0.5, h - 0.5, w - 1.5, h - 0.5),
                    true, "rejected", true);
        }
        return removed;
    }

    /** The `count` columns whose energies add up to least, ties to the left, in left-to-right order. */
    public static List<Integer> cheapestColumns(List<List<Integer>> energies, int count) {
        int w = energies.get(0).size();
        int[] totals = new int[w];
        for (int c = 0; c < w; c++) {
            for (List<Integer> row : energies) {
                totals[c] += row.get(c);
            }
        }
        List<Integer> chosen = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            int pick = -1;
            for (int c = 0; c < w; c++) {
                if (!chosen.contains(c) && (pick < 0 || totals[c] < totals[pick])) {
                    pick = c;
                }
            }
            chosen.add(pick);
        }
        Collections.sort(chosen);
        return chosen;
    }

    /** The energy, in the original image, of the pixels removed. */
    private static int lost(List<List<Integer>> energies, List<List<Integer>> removed) {
        int total = 0;
        for (int r = 0; r < energies.size(); r++) {
            for (int c : removed.get(r)) {
                total += energies.get(r).get(c);
            }
        }
        return total;
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Seam");
        t.legend("rejected", "Removed");
        List<List<Integer>> start = new ArrayList<>();
        for (Json row : input.get("image").asList()) {
            List<Integer> values = new ArrayList<>();
            for (int x : row.asIntArray()) {
                values.add(x);
            }
            start.add(values);
        }
        int h = start.size();
        int width = start.get(0).size();
        int seams = input.get("seams").asInt();
        String spec = "{\"x_min\":-0.5,\"x_max\":" + (width - 0.5) + ",\"y_min\":-0.5,\"y_max\":" + (h - 0.5) + "}";
        TracedPlane picture = t.plane("picture", Json.parse(spec));
        TracedPlane heat = t.plane("energy", Json.parse(spec));
        List<String> rows = new ArrayList<>();
        for (int r = 0; r < h; r++) {
            rows.add(String.valueOf(r));
        }
        List<String> cols = new ArrayList<>();
        for (int c = 0; c < width; c++) {
            cols.add(String.valueOf(c));
        }
        TracedGrid cost = t.table("cost", rows, cols);
        show(picture, start, width, 9);
        List<List<Integer>> image = new ArrayList<>();
        for (List<Integer> row : start) {
            image.add(new ArrayList<>(row));
        }
        List<List<Integer>> carved = seamCarving(image, seams, picture, heat, cost, t);

        // Compare with two ways that ignore the picture's content: crop the right edge, or drop whole columns.
        List<List<Integer>> energies = energies(start);
        List<Integer> columns = cheapestColumns(energies, seams);
        List<List<Integer>> cropped = new ArrayList<>();
        List<List<Integer>> dropped = new ArrayList<>();
        for (int r = 0; r < h; r++) {
            List<Integer> right = new ArrayList<>();
            for (int c = width - seams; c < width; c++) {
                right.add(c);
            }
            cropped.add(right);
            dropped.add(new ArrayList<>(columns));
        }
        t.set("energy lost by cropping", lost(energies, cropped));
        t.set("energy lost by dropping columns", lost(energies, dropped));
        t.set("energy lost by seams", lost(energies, carved));
        int narrow = width - seams;
        List<List<List<Integer>>> kept = new ArrayList<>();
        for (List<List<Integer>> gone : List.of(cropped, dropped, carved)) {
            List<List<Integer>> pictureKept = new ArrayList<>();
            for (int r = 0; r < h; r++) {
                List<Integer> row = new ArrayList<>();
                for (int c = 0; c < width; c++) {
                    if (!gone.get(r).contains(c)) {
                        row.add(start.get(r).get(c));
                    }
                }
                pictureKept.add(row);
            }
            kept.add(pictureKept);
        }
        int across = 3 * narrow + 2; // three pictures with a column between each
        TracedPlane side = t.plane("crop, columns, seams", Json.parse("{\"x_min\":-0.5,\"x_max\":" + (across - 0.5)
                + ",\"y_min\":-2.5,\"y_max\":" + (h - 0.5) + "}"));
        side.setField(SHARP * across, SHARP * (h + 2), (x, y) -> {
            int c = Math.min(across - 1, (int) (x + 0.5));
            int row = Math.min(h + 1, (int) (y + 2.5)); // rows 0 and 1 are blank, for the names
            if (row < 2 || c % (narrow + 1) == narrow) {
                return GONE;
            }
            return kept.get(c / (narrow + 1)).get(h + 1 - row).get(c % (narrow + 1));
        }, false, 0, 9);
        String[] names = {"cropped", "columns", "seams"};
        for (int k = 0; k < names.length; k++) {
            side.add(k * (narrow + 1) + (narrow - 1) / 2.0, -1.0, names[k], "diamond");
        }
        t.note("Left to right: cropped, " + seams + " cheapest columns dropped, " + seams + " seams carved");
    }
}
