// Dynamic time warping: how alike two series are when either may run faster or slower in places.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class DynamicTimeWarping {
    private DynamicTimeWarping() {}

    /** Sample i of a matched with sample j of b. */
    public record Match(int i, int j) {}

    /**
     * Match every sample of a with one or more samples of b, and the other way round, keeping both
     * in order, so that the total of |a[i] - b[j]| over the matched pairs is as small as possible.
     * Return the matched pairs from first to last. Both series have at least one sample.
     */
    public static List<Match> warp(int[] a, int[] b, Tracer t) {
        int n = a.length, m = b.length;
        // Draw a above b: x is the time, y the value, and a is lifted clear of b.
        int high = Math.max(Arrays.stream(a).max().orElseThrow(), Arrays.stream(b).max().orElseThrow());
        int lift = high + 2;
        TracedPlane series = t.plane("series", Json.parse("{\"x_min\": 0, \"x_max\": " + (Math.max(Math.max(n, m), 2) - 1)
                + ", \"y_min\": 0, \"y_max\": " + (lift + high + 1) + ", \"x_label\": \"time\"}"));
        List<double[]> line = new ArrayList<>();
        for (int r = 0; r < n; r++) {
            series.add(r, a[r] + lift, r == 0 ? "a" : null, "dot");
            line.add(new double[] {r, a[r] + lift});
        }
        series.path("a", line, false, null);
        line = new ArrayList<>();
        for (int c = 0; c < m; c++) {
            series.add(c, b[c], c == 0 ? "b" : null, "dot");
            line.add(new double[] {c, b[c]});
        }
        series.path("b", line, false, null);

        // cost[i][j]: the cheapest warping of a[0..i] against b[0..j].
        List<String> rowLabels = new ArrayList<>();
        for (int v : a) {
            rowLabels.add(String.valueOf(v));
        }
        List<String> colLabels = new ArrayList<>();
        for (int v : b) {
            colLabels.add(String.valueOf(v));
        }
        TracedGrid cost = t.table("cost", rowLabels, colLabels);
        for (int r = 0; r < n; r++) {
            for (int c = 0; c < m; c++) {
                int apart = Math.abs(a[r] - b[c]);
                if (r == 0 && c == 0) {
                    cost.set(r, c, apart);
                } else if (r == 0) {
                    int left = cost.get(r, c - 1); // b runs on while a waits at its first sample
                    cost.set(r, c, apart + left);
                } else if (c == 0) {
                    int above = cost.get(r - 1, c);
                    cost.set(r, c, apart + above);
                } else {
                    int diagonal = cost.get(r - 1, c - 1); // both move on
                    int above = cost.get(r - 1, c); // a moves on, b waits
                    int left = cost.get(r, c - 1); // b moves on, a waits
                    cost.set(r, c, apart + Math.min(diagonal, Math.min(above, left)));
                }
            }
        }
        t.set("distance", cost.value(n - 1, m - 1));

        // Walk back from the corner along the cheapest steps, and join each matched pair in the picture.
        List<Match> pairs = new ArrayList<>();
        int i = n - 1, j = m - 1;
        while (true) {
            cost.mark(i, j, "path");
            series.path("a" + i + "-b" + j, List.of(new double[] {i, a[i] + lift}, new double[] {j, b[j]}), false, "path");
            pairs.add(new Match(i, j));
            if (i == 0 && j == 0) {
                break;
            }
            if (i == 0) {
                j--;
            } else if (j == 0) {
                i--;
            } else {
                int diagonal = cost.value(i - 1, j - 1);
                int above = cost.value(i - 1, j);
                int left = cost.value(i, j - 1);
                if (diagonal <= above && diagonal <= left) {
                    i--;
                    j--;
                } else if (above <= left) {
                    i--;
                } else {
                    j--;
                }
            }
        }
        Collections.reverse(pairs);
        return pairs;
    }

    public static void run(Json input, Tracer t) {
        warp(input.get("a").asIntArray(), input.get("b").asIntArray(), t);
    }
}
